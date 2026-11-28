#!/usr/bin/env python3
"""Clean up the Ghidra function map and find entry points Ghidra missed.

1. ExportPS2Functions.java writes End = body.getMaxAddress() + 1, which for
   functions with non-contiguous bodies (tail-call chunks) spans everything up
   to the far chunk -- a function of 28 bytes can claim tens of kilobytes
   and shadow thousands of function-table slots, the syscall stubs among them. Each
   function is clamped to the next function start; the fixed map is written to
   work/functions.csv.

2. Ghidra only creates functions it reaches through direct calls, so routines
   referenced only through vtables, callback tables or function pointers (e.g.
   empty virtual methods `jr $ra; nop`) are left undefined, and the runtime
   aborts with `guest-branch:missing-target` when the game JALRs into them.
   Emit PS2Recomp entry_points for code addresses that are
     * stored as 32-bit words in data (the data segment, .ctors, .dtors),
     * materialised in code with `lui rX, hi` + `addiu/ori rY, rX, lo`, or
     * J/JAL targets (orphaned tail-call chunks after step 1),
   and that either fall in a gap not covered by any function, or start right
   after a `jr $ra; <delay slot>` pair inside one (two functions merged).

usage: tools/prepare_function_map.py [elf] [functions.csv] [entry_points.toml] [fixed.csv]
"""
import csv
import struct
import sys
from bisect import bisect_right
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
args = sys.argv[1:] + [None] * 4
elf_path = Path(args[0] or ROOT / "game/SLUS_213.73")
csv_path = Path(args[1] or ROOT / "config/functions.csv")
out_path = Path(args[2] or ROOT / "config/entry_points.toml")
fixed_csv_path = Path(args[3] or ROOT / "work/functions.csv")

JR_RA = 0x03E00008

# --- ELF segments -----------------------------------------------------------
data = elf_path.read_bytes()
e_phoff, = struct.unpack_from("<I", data, 0x1C)
e_phentsize, e_phnum = struct.unpack_from("<HH", data, 0x2A)

segments = []  # (vaddr, bytes, executable)
for i in range(e_phnum):
    p_type, p_offset, p_vaddr, _, p_filesz, _, p_flags, _ = struct.unpack_from(
        "<8I", data, e_phoff + i * e_phentsize)
    if p_type == 1 and p_filesz:
        segments.append((p_vaddr, data[p_offset:p_offset + p_filesz], bool(p_flags & 1)))

text_base, text, _ = next(s for s in segments if s[2])

# The executable segment of this ELF holds more than code: .vutext (VU
# microcode, not MIPS) and .ctors/.dtors (tables of function pointers) follow
# .text in it. Code is .text alone; the rest of the segment is data to look
# for pointers in.
e_shoff, = struct.unpack_from("<I", data, 0x20)
e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 0x2E)
data_blobs = [(base, blob) for base, blob, executable in segments if not executable]
if e_shoff and e_shnum:
    headers = [struct.unpack_from("<10I", data, e_shoff + i * e_shentsize) for i in range(e_shnum)]
    names = headers[e_shstrndx][4]
    for sh_name, _, _, sh_addr, _, sh_size, *_ in headers:
        name = data[names + sh_name:data.index(b"\0", names + sh_name)]
        if name == b".text" and text_base <= sh_addr and sh_addr + sh_size <= text_base + len(text):
            rest = (sh_addr + sh_size + 3) & ~3
            data_blobs.append((rest, text[rest - text_base:]))
            text = text[sh_addr - text_base:sh_addr - text_base + sh_size]
            text_base = sh_addr
text_end = text_base + len(text)


def word_at(addr):
    return struct.unpack_from("<I", text, addr - text_base)[0]


# --- 1. Function map --------------------------------------------------------
# Labels are exported alongside functions: the script's own entry_* labels plus
# Ghidra's switch labels (caseD_*, default, switchD_*) and LAB_*. Treating
# those as function starts would cut switch-based functions at their first case.
LABEL_PREFIXES = ("entry_", "caseD_", "default", "switchD_", "LAB_")


def is_label(row):
    return row["Name"].startswith(LABEL_PREFIXES)


with csv_path.open() as f:
    rows = list(csv.DictReader(f))
known_starts = {int(r["Start"], 16) for r in rows}
func_rows = sorted((r for r in rows if not is_label(r)),
                   key=lambda r: int(r["Start"], 16))
starts = [int(r["Start"], 16) for r in func_rows]

clamped = 0
for i, r in enumerate(func_rows):
    if i + 1 < len(starts) and int(r["End"], 16) > starts[i + 1]:
        r["End"] = f"0x{starts[i + 1]:08X}"
        clamped += 1
ends = [int(r["End"], 16) for r in func_rows]


def containing_function(addr):
    i = bisect_right(starts, addr) - 1
    return starts[i] if i >= 0 and starts[i] <= addr < ends[i] else None


dropped_labels = []
fixed_csv_path.parent.mkdir(parents=True, exist_ok=True)
with fixed_csv_path.open("w", newline="") as f:
    w = csv.DictWriter(f, fieldnames=["Name", "Start", "End", "Size"])
    w.writeheader()
    for r in rows:
        if is_label(r):
            start = int(r["Start"], 16)
            owner = containing_function(start)
            if owner is None:
                dropped_labels.append(start)  # owner was clamped; re-added as an entry point
                continue
            owner_end = ends[starts.index(owner)]
            if int(r["End"], 16) > owner_end:
                r["End"] = f"0x{owner_end:08X}"
        w.writerow(r)

# --- 2. Missing entry points ------------------------------------------------
def is_candidate(addr):
    if addr & 3 or not (text_base <= addr < text_end):
        return False
    if containing_function(addr) is None:
        if addr in known_starts and addr not in dropped_labels:
            return False
        return word_at(addr) != 0 or word_at(addr - 4) == JR_RA  # skip zero padding
    if addr in known_starts:
        return False
    return addr - 8 >= text_base and word_at(addr - 8) == JR_RA


found = {}

# Pointers stored in data.
for base, blob in data_blobs:
    for off in range(0, len(blob) - 3, 4):
        value, = struct.unpack_from("<I", blob, off)
        if is_candidate(value):
            found.setdefault(value, f"data@0x{base + off:08X}")

# lui/addiu|ori address construction and J/JAL targets in code.
hi = {}
for off in range(0, len(text), 4):
    pc = text_base + off
    insn, = struct.unpack_from("<I", text, off)
    op, rs, rt, imm = insn >> 26, (insn >> 21) & 31, (insn >> 16) & 31, insn & 0xFFFF
    if op == 0x0F:  # lui
        hi[rt] = imm << 16
        continue
    if op in (0x09, 0x0D) and rs in hi:  # addiu / ori
        lo = imm - 0x10000 if (op == 0x09 and imm & 0x8000) else imm
        value = (hi[rs] + lo) & 0xFFFFFFFF
        if is_candidate(value):
            found.setdefault(value, f"code@0x{pc:08X}")
    if op in (0x02, 0x03):  # j / jal
        target = ((pc + 4) & 0xF0000000) | ((insn & 0x03FFFFFF) << 2)
        if containing_function(target) is None and is_candidate(target):
            found.setdefault(target, f"jump@0x{pc:08X}")
    if op in (0x02, 0x03) or (op == 0 and (insn & 0x3F) in (0x08, 0x09)):
        hi.clear()  # crude basic-block boundary
    elif op not in (0x2B, 0x3F, 0x1F, 0x23, 0x37):
        hi.pop(rt, None)  # rt overwritten (stores don't write rt)

# Labels Ghidra placed in code that no function owns any more (they were
# swallowed by the bogus ranges fixed in step 1).
for addr in dropped_labels:
    if text_base <= addr < text_end:
        found.setdefault(addr, "ghidra-label")

# First instruction of every uncovered gap (after zero padding): code that
# follows a function end is almost always another function or a tail chunk.
cursor = text_base
for start, end in zip(starts + [text_end], ends + [text_end]):
    gap = cursor
    while gap < min(start, text_end) and word_at(gap) == 0:
        gap += 4
    if gap < start:
        found.setdefault(gap, "gap-start")
    cursor = max(cursor, end)

lines = [
    "# Generated by tools/prepare_function_map.py -- do not edit by hand.",
    f"# {len(found)} entry points Ghidra did not define (vtable / callback / tail-chunk targets).",
    "entry_points = [",
]
lines += [f'  "0x{addr:08X}",  # {src}' for addr, src in sorted(found.items())]
lines.append("]")
out_path.write_text("\n".join(lines) + "\n")

in_gap = sum(1 for a in found if containing_function(a) is None)
print(f"clamped {clamped} non-contiguous functions, dropped {len(dropped_labels)} orphan labels -> {fixed_csv_path}")
print(f"{len(found)} entry points ({in_gap} in gaps, {len(found) - in_gap} after jr $ra) -> {out_path}")

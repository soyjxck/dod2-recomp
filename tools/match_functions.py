#!/usr/bin/env python3
"""Find the functions of another ELF in this game's ELF.

Drakengard 2 is built on the engine of Drakengard and against the same SDK
(the library idents in both ELFs say 2800), so much of what was worked out
for the first game has a twin here at another address. Two functions match
when their instructions are equal once everything the linker fills in is
masked: jump targets, the halves of an address (`lui` and the instruction
that completes it) and offsets from `$gp`.

usage: tools/match_functions.py <other-elf> <other-functions.csv> [address...]

With addresses (hex, of the other ELF): print where each one is here.
Without: write every one-to-one match to work/matches.csv
(other address, this address, instructions, the other map's name).
"""
import csv
import struct
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LABEL_PREFIXES = ("entry_", "caseD_", "default", "switchD_", "LAB_")
MIN_INSTRUCTIONS = 6  # shorter than this and a match says nothing

# I-type instructions that add a 16-bit immediate to a base register.
ADDRESS_OPS = {0x09, 0x0D} | set(range(0x20, 0x30)) | {0x1A, 0x1B, 0x1E, 0x1F, 0x31, 0x36, 0x37, 0x39, 0x3E, 0x3F}
STORE_OPS = {0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x1F, 0x39, 0x3E, 0x3F}


class Image:
    def __init__(self, elf_path, csv_path):
        data = Path(elf_path).read_bytes()
        e_phoff, = struct.unpack_from("<I", data, 0x1C)
        e_phentsize, e_phnum = struct.unpack_from("<HH", data, 0x2A)
        self.segments = []
        for i in range(e_phnum):
            p = struct.unpack_from("<8I", data, e_phoff + i * e_phentsize)
            if p[0] == 1 and p[4]:
                self.segments.append((p[2], data[p[1]:p[1] + p[4]]))
        with open(csv_path, newline="") as f:
            rows = [r for r in csv.DictReader(f) if not r["Name"].startswith(LABEL_PREFIXES)]
        rows.sort(key=lambda r: int(r["Start"], 16))
        self.functions = {}  # start -> (end, name)
        for row, following in zip(rows, rows[1:] + [None]):
            start, end = int(row["Start"], 16), int(row["End"], 16)
            if following is not None:
                end = min(end, int(following["Start"], 16))  # non-contiguous bodies
            self.functions[start] = (end, row["Name"])

    def words(self, start, end):
        for base, raw in self.segments:
            if base <= start and end <= base + len(raw):
                return struct.unpack_from(f"<{(end - start) // 4}I", raw, start - base)
        return ()

    def signature(self, start):
        end, _ = self.functions[start]
        out = []
        upper = set()  # registers holding the upper half of an address
        for word in self.words(start, end):
            op, rs, rt = word >> 26, (word >> 21) & 31, (word >> 16) & 31
            if op in (0x02, 0x03):
                word &= 0xFC000000
            elif op == 0x0F:
                word &= 0xFFFF0000
                upper.add(rt)
                out.append(word)
                continue
            elif op in ADDRESS_OPS and (rs in upper or rs == 28):
                word &= 0xFFFF0000
            # What the instruction writes no longer holds half an address.
            if op == 0x00:
                upper.discard((word >> 11) & 31)
            elif op not in STORE_OPS and op not in (0x01, 0x04, 0x05, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17):
                upper.discard(rt)
            out.append(word)
        while out and out[-1] == 0:
            out.pop()  # padding after the last instruction
        return tuple(out)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    other = Image(sys.argv[1], sys.argv[2])
    fixed = ROOT / "work/functions.csv"
    here = Image(ROOT / "game/SLUS_213.73", fixed if fixed.exists() else ROOT / "config/functions.csv")

    by_signature = defaultdict(list)
    for start in here.functions:
        by_signature[here.signature(start)].append(start)
    other_count = defaultdict(int)
    signatures = {start: other.signature(start) for start in other.functions}
    for signature in signatures.values():
        other_count[signature] += 1

    wanted = [int(a, 16) for a in sys.argv[3:]]
    if wanted:
        for address in wanted:
            if address not in other.functions:
                print(f"{address:08X}: not a function start in the other map")
                continue
            signature = signatures[address]
            found = by_signature.get(signature, [])
            note = "" if len(signature) >= MIN_INSTRUCTIONS else "  (short: weak evidence)"
            print(f"{address:08X} {other.functions[address][1]} ({len(signature)} instructions) -> "
                  + (", ".join(f"{a:08X}" for a in found) or "no match") + note)
        return

    matches = []
    for start, signature in sorted(signatures.items()):
        found = by_signature.get(signature, [])
        if len(signature) >= MIN_INSTRUCTIONS and len(found) == 1 and other_count[signature] == 1:
            matches.append((start, found[0], len(signature), other.functions[start][1]))
    out = ROOT / "work/matches.csv"
    out.parent.mkdir(exist_ok=True)
    with out.open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["Other", "Here", "Instructions", "Name"])
        for a, b, n, name in matches:
            writer.writerow([f"0x{a:08X}", f"0x{b:08X}", n, name])
    covered = sum(n for _, _, n, _ in matches) * 4
    print(f"{len(matches)} of {len(other.functions)} functions of the other ELF found here "
          f"({covered // 1024} KB of code) -> {out.relative_to(ROOT)}")


if __name__ == "__main__":
    main()

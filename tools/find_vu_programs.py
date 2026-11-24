#!/usr/bin/env python3
"""Find the VU1 microprograms in the game's executable that no recording holds.

A recording (tools/record_vu_programs.sh) only holds the programs that ran
while it was made, and a part of the game nobody recorded runs its programs on
the interpreter, several times slower: the knights scene after the royal duel
and the Verse 3 flight ran at half speed and less until they were recorded,
and the sound broke up. The game keeps all its VU1 code in SLUS_213.73, as DMA
packets that upload it with VIF MPG commands: most behind ref tags (id 3) whose
data is the MPG and the code, a few inline in cnt packets. This writes every
packet no recording holds as a program profile directory, in the layout
PS2_VU_PROGRAM_PROFILE records, for the build to compile with the recordings.

Each found program goes into a recorded image in place of a sibling loaded at
the same address (the rest of micro memory as it was recorded, for the calls
that leave the program), and is entered where the siblings were whenever both
have the same pair there, at the branches of the jump table a program loaded
at 0 starts with, or else where it is loaded. The same jump table entries are
added to recorded images where no run took them. Without recordings every
program stands alone, entered at those places.

The output is game code and stays in work/, like the recordings.

usage: tools/find_vu_programs.py [--recorded work/vu_profile] [--game game/SLUS_213.73]
                                 [--output work/vu_profile_found]
"""

import argparse
import importlib.util
import struct
import sys
from pathlib import Path

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent.parent
_spec = importlib.util.spec_from_file_location(
    "vu_program_manifest", ROOT / "PS2Recomp" / "tools" / "vu_program_manifest.py")
manifest = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(manifest)
PAIRS = manifest.PAIRS
CODE_SIZE = manifest.CODE_SIZE
B = 0x20  # lower opcode of an unconditional branch


def segments(elf):
    """(file offset, address, size) of each loaded segment."""
    phoff, = struct.unpack_from("<I", elf, 0x1C)
    phsize, phnum = struct.unpack_from("<HH", elf, 0x2A)
    found = []
    for index in range(phnum):
        kind, offset, address, _, size = struct.unpack_from("<5I", elf, phoff + index * phsize)
        if kind == 1:
            found.append((offset, address, size))
    return found


def mpg_uploads(elf, start, end):
    """The MPG uploads of a VIF stream of NOPs and MPGs, or None if it is something else."""
    uploads, position = [], start
    while position < end:
        code, = struct.unpack_from("<I", elf, position)
        position += 4
        command = (code >> 24) & 0x7F
        if command == 0x4A:
            count, first = (code >> 16) & 0xFF or 256, code & 0xFFFF
            if position + count * 8 > end or first + count > PAIRS:
                return None
            uploads.append((position, first, count))
            position += count * 8
        elif command not in manifest.ONE_WORD_VIF or (command == 0 and code):
            return None
    return uploads


def packets_in(elf):
    """Each upload packet as [(code bytes, first pair, pairs)]."""
    found = list(manifest.uploads_in(elf))
    loaded = segments(elf)
    seen = set()
    for tag in range(0, len(elf) - 15, 16):
        word, address = struct.unpack_from("<II", elf, tag)
        if (word >> 28) & 7 != 3 or not word & 0xFFFF:
            continue
        address &= 0x0FFFFFFF
        offset = next((o + address - a for o, a, s in loaded if a <= address < a + s), None)
        if offset is None or offset in seen:
            continue
        uploads = mpg_uploads(elf, offset, offset + (word & 0xFFFF) * 16)
        if uploads:
            seen.add(offset)
            found.append(uploads)
    return [[(elf[o:o + c * 8], f, c) for o, f, c in packet] for packet in found]


def load_recorded(directories):
    images, entries = {}, {}
    for directory in directories:
        listing = directory / "entries.txt"
        if not listing.is_file():
            continue
        for line in listing.read_text().splitlines():
            fields = line.split()
            if len(fields) != 2:
                continue
            name, pc = fields[0], int(fields[1], 16) // 8
            if name not in images:
                images[name] = (directory / f"vu1-{name}.code").read_bytes()
            entries.setdefault(name, set()).add(pc)
    return images, entries


def holds(code, packet):
    return all(code[f * 8:(f + c) * 8] == chunk for chunk, f, c in packet)


def inside(pc, packet):
    return any(f <= pc < f + c for _, f, c in packet)


def table_entries(code, packet):
    """The branches among the first six pairs of a program loaded at 0."""
    if packet[0][1] != 0:
        return set()
    return {pc for pc in range(6)
            if inside(pc, packet) and struct.unpack_from("<I", code, pc * 8)[0] >> 25 == B}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--recorded", type=Path, action="append",
                        help="a recorded profile directory (default work/vu_profile)")
    parser.add_argument("--game", type=Path, default=ROOT / "game" / "SLUS_213.73")
    parser.add_argument("--output", type=Path, default=ROOT / "work" / "vu_profile_found")
    args = parser.parse_args()
    recorded = args.recorded or [ROOT / "work" / "vu_profile"]
    if args.output.resolve() in [r.resolve() for r in recorded]:
        parser.error("--output must not be a recorded profile")

    packets = packets_in(args.game.read_bytes())
    images, entries = load_recorded(recorded)
    held, siblings = set(), {}
    for index, packet in enumerate(packets):
        for name in sorted(images):
            if holds(images[name], packet):
                held.add(index)
                siblings.setdefault(packet[0][1], []).append((name, packet))

    lines, codes = [], {}

    def add(code, pcs):
        name = f"{manifest.fnv(code):016x}"
        codes[name] = bytes(code)
        lines.extend(f"{name} {pc * 8:x}" for pc in sorted(pcs))

    added = 0
    for name in sorted(images):
        code = images[name]
        new = set()
        for packet in packets:
            if holds(code, packet):
                new |= table_entries(code, packet)
        new -= entries[name]
        if new:
            added += len(new)
            add(code, new)

    found = 0
    for index, packet in enumerate(packets):
        if index in held:
            continue
        first = packet[0][1]
        family = siblings.get(first, [])
        code = bytearray(images[family[0][0]] if family else bytes(CODE_SIZE))
        if family:
            for _, f, c in family[0][1]:
                code[f * 8:(f + c) * 8] = bytes(c * 8)
        for chunk, f, c in packet:
            code[f * 8:(f + c) * 8] = chunk
        # A sibling's entry counts where both programs have the same pair:
        # programs of one kind share their entry code, others start elsewhere.
        pcs = {pc for name, sibling in family for pc in entries[name]
               if inside(pc, sibling) and inside(pc, packet)
               and (pc == first or images[name][pc * 8:pc * 8 + 8] == code[pc * 8:pc * 8 + 8])}
        pcs |= table_entries(code, packet) or ({first} if not pcs else set())
        add(code, pcs)
        found += 1

    # A file that would not change is left alone, so that a run that finds
    # the same programs does not make the build compile them again.
    def write(path, data):
        if not path.is_file() or path.read_bytes() != data:
            path.write_bytes(data)

    args.output.mkdir(parents=True, exist_ok=True)
    for old in args.output.glob("vu1-*.code"):
        if old.stem[4:] not in codes:
            old.unlink()
    for name, code in codes.items():
        write(args.output / f"vu1-{name}.code", code)
    write(args.output / "entries.txt", "".join(line + "\n" for line in lines).encode())
    print(f"find_vu_programs: {len(packets)} upload packets in {args.game.name}, {len(held)} recorded; "
          f"{found} found and {added} jump table entries added, {len(lines)} entries in {len(codes)} images")


if __name__ == "__main__":
    main()

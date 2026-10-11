#!/usr/bin/env python3
"""Find the code that materialises an address with a lui/addiu (or ori) pair.

usage: tools/find_refs.py <address> [<address> ...]

Prints the guest address of each pair and the function it is in (from
config/functions.csv). Use it to find who refers to a virtual table, a string
or a global: the constructors of a class are where its table is stored.
"""
import bisect
import csv
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    targets = {int(a, 0) for a in sys.argv[1:]}
    data = (ROOT / "game/SLUS_213.73").read_bytes()
    phoff = struct.unpack_from("<I", data, 0x1C)[0]
    phnum = struct.unpack_from("<H", data, 0x2C)[0]
    functions = []
    with open(ROOT / "config/functions.csv") as handle:
        for row in csv.reader(handle):
            try:
                functions.append((int(row[1], 16), row[0]))
            except (ValueError, IndexError):
                continue
    functions.sort()
    starts = [f[0] for f in functions]

    def owner(address):
        i = bisect.bisect_right(starts, address) - 1
        return f"{functions[i][1]}+0x{address - functions[i][0]:x}" if i >= 0 else "?"

    for i in range(phnum):
        p_type, offset, vaddr, _, filesz, _, flags, _ = struct.unpack_from("<8I", data, phoff + i * 32)
        if p_type != 1 or not (flags & 1):
            continue
        words = struct.unpack_from(f"<{filesz // 4}I", data, offset)
        upper = {}  # register -> (value, index of the lui)
        for index, word in enumerate(words):
            op, rs, rt, imm = word >> 26, (word >> 21) & 31, (word >> 16) & 31, word & 0xFFFF
            if op == 0x0F:  # lui
                upper[rt] = (imm << 16, index)
            elif op in (0x09, 0x0D) and rs in upper and index - upper[rs][1] <= 12:
                value = upper[rs][0] + (imm - 0x10000 if op == 0x09 and imm & 0x8000 else imm)
                if value & 0xFFFFFFFF in targets:
                    address = vaddr + index * 4
                    print(f"{value & 0xFFFFFFFF:08x} at {address:08x}  {owner(address)}")
            if op == 0 and (word & 0x3F) in (8, 9) or op in (2, 3):
                pass  # the pair may straddle a call's delay slot; keep going


if __name__ == "__main__":
    main()

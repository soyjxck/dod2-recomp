#!/usr/bin/env python3
"""List the direct calls (jal) and jumps (j) to guest addresses.

usage: tools/find_calls.py <address> [<address> ...]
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
                if not row[0].startswith("entry_"):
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
        for index, word in enumerate(struct.unpack_from(f"<{filesz // 4}I", data, offset)):
            if word >> 26 in (2, 3):
                address = vaddr + index * 4
                target = (address & 0xF0000000) | ((word & 0x03FFFFFF) << 2)
                if target in targets:
                    print(f"{'jal' if word >> 26 == 3 else 'j  '} {target:08x} at {address:08x}  {owner(address)}")


if __name__ == "__main__":
    main()

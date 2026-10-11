#!/usr/bin/env python3
"""Compare memory dumps (DRAKENGARD2_RAMDUMP) word by word.

usage: tools/ram_diff.py <first>-<last> <dump> <dump> [<dump>...] [--float]

Prints the words in the address range (hex) that differ between any two of
the dumps, one line per word with its value in each dump; --float prints
them as floats as well.
"""
import struct
import sys


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    as_float = "--float" in sys.argv
    if len(args) < 3:
        sys.exit(__doc__)
    first, last = (int(x, 16) for x in args[0].split("-"))
    dumps = [open(path, "rb").read() for path in args[1:]]
    for address in range(first & ~3, last, 4):
        words = [d[address:address + 4] for d in dumps]
        if len(set(words)) == 1:
            continue
        line = f"{address:08x}:"
        for word in words:
            value = struct.unpack("<I", word)[0]
            line += f" {value:08x}"
            if as_float:
                line += f" ({struct.unpack('<f', word)[0]:.4g})"
        print(line)


if __name__ == "__main__":
    main()

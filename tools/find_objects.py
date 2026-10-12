#!/usr/bin/env python3
"""Find the objects of the game's classes in a memory dump.

usage: tools/find_objects.py <ram dump> [name-prefix ...]

For every class tools/class_tables.py knows a virtual table of, the words of
the dump (DRAKENGARD2_RAMDUMP) that hold the table's address: each is the
table word of a live object, or of one that was freed and not written over.
Prints the address of the word; where in its object that is depends on the
class (the game's actors keep it at +0x00).
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from class_tables import classes  # noqa: E402


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    ram = Path(sys.argv[1]).read_bytes()
    prefixes = sys.argv[2:]
    tables = {}
    for name, _, addresses in classes():
        if prefixes and not any(name.startswith(p) for p in prefixes):
            continue
        for address in addresses:
            tables[address] = name
    words = struct.unpack_from(f"<{len(ram) // 4}I", ram, 0)
    found = {}
    # (From where the ELF keeps its data: the code only builds these addresses.)
    for index in range(0x41B380 // 4, len(words)):
        name = tables.get(words[index])
        if name:
            found.setdefault(name, []).append(index * 4)
    for name in sorted(found):
        places = found[name]
        shown = " ".join(f"{p:08x}" for p in places[:12])
        print(f"{name:28s} {len(places):4d}  {shown}{' ...' if len(places) > 12 else ''}")


if __name__ == "__main__":
    main()

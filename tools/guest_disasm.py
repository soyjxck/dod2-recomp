#!/usr/bin/env python3
"""Print the guest instructions of an address range, from the comments the
recompiler leaves in recompiled/*.cpp (address, raw word, disassembly).

usage: tools/guest_disasm.py <start> <end>      (hex addresses)
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
start, end = int(sys.argv[1], 16), int(sys.argv[2], 16)
pattern = re.compile(r"^\s*// (0x[0-9a-f]+): (0x[0-9a-f]+)\s+(.*)$")
lines = {}
for path in (ROOT / "recompiled").glob("*.cpp"):
    # File names end in _0x<start address>; skip the ones that start past the range.
    match = re.search(r"_0x([0-9a-f]+)\.cpp$", path.name)
    if not match or int(match.group(1), 16) >= end:
        continue
    if int(match.group(1), 16) < start - 0x4000:
        continue
    for line in path.open(errors="ignore"):
        found = pattern.match(line)
        if found:
            address = int(found.group(1), 16)
            if start <= address < end:
                lines.setdefault(address, f"{address:08x}: {int(found.group(2), 16):08x}  {found.group(3).strip()}")
for address in sorted(lines):
    print(lines[address])

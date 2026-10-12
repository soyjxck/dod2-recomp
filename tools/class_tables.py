#!/usr/bin/env python3
"""List the classes the ELF keeps type information for, with their virtual tables.

usage: tools/class_tables.py [text ...]        # -> name, type function, tables

The game was built with a g++ that makes a class's type_info in a function of
its own (`__tf<name>`), which refers to the class's mangled name ("12CActorPlayer",
or with its namespace "Q25Andot8CActorAh"); a virtual table's second word
points at that function. So: name -> the function that builds its address ->
the data words holding the function's address. The word an object keeps for
its class (wherever the class puts it; the game's actors at +0x64) is the
table's address, 4 below that data word.

A class listed with no table is abstract or was never given one of its own;
one with several has a table for each base it is seen through. With arguments,
only the classes whose name holds one of them.
"""
import bisect
import csv
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

NAME = re.compile(rb"(?<![0-9A-Za-z_])(Q[2-9])?((?:[0-9]{1,2}[A-Za-z_][A-Za-z0-9_]*)+)\x00")


def load():
    data = (ROOT / "game/SLUS_213.73").read_bytes()
    phoff = struct.unpack_from("<I", data, 0x1C)[0]
    phnum = struct.unpack_from("<H", data, 0x2C)[0]
    segments = []
    for i in range(phnum):
        p_type, offset, vaddr, _, filesz, _, flags, _ = struct.unpack_from("<8I", data, phoff + i * 32)
        if p_type == 1:
            segments.append((offset, vaddr, filesz, flags))
    return data, segments


def demangle(count, text):
    """'12CActorPlayer' -> 'CActorPlayer'; ('Q2', '5Andot8CActorAh') -> 'Andot::CActorAh'."""
    parts = []
    while text:
        digits = re.match(r"[0-9]+", text)
        if not digits:
            return None
        # (A name may begin with what looks like the second digit of a length.)
        for width in (len(digits.group()), 1):
            length = int(text[:width])
            if 3 <= length <= len(text) - width and not text[width].isdigit():
                parts.append(text[width:width + length])
                text = text[width + length:]
                break
        else:
            return None
    if len(parts) != (int(count[1:]) if count else 1):
        return None
    return "::".join(parts)


def classes():
    data, segments = load()

    def address_of(offset):
        for seg_offset, vaddr, filesz, _ in segments:
            if seg_offset <= offset < seg_offset + filesz:
                return vaddr + offset - seg_offset
        return None

    names = {}  # address of the name -> class
    for match in NAME.finditer(data):
        name = demangle(match.group(1).decode() if match.group(1) else "", match.group(2).decode())
        address = address_of(match.start())
        if name and address is not None:
            names[address] = name

    functions = []
    with open(ROOT / "config/functions.csv") as handle:
        for row in csv.reader(handle):
            try:
                functions.append(int(row[1], 16))
            except (ValueError, IndexError):
                continue
    functions.sort()

    # The functions that build a name's address (lui + addiu/ori).
    builders = {}  # function -> class
    for seg_offset, vaddr, filesz, flags in segments:
        if not flags & 1:
            continue
        words = struct.unpack_from(f"<{filesz // 4}I", data, seg_offset)
        upper = {}
        for index, word in enumerate(words):
            op, rs, rt, imm = word >> 26, (word >> 21) & 31, (word >> 16) & 31, word & 0xFFFF
            if op == 0x0F:
                upper[rt] = (imm << 16, index)
            elif op in (0x09, 0x0D) and rs in upper and index - upper[rs][1] <= 12:
                value = (upper[rs][0] + (imm - 0x10000 if op == 0x09 and imm & 0x8000 else imm)) & 0xFFFFFFFF
                if value in names:
                    at = vaddr + index * 4
                    function = functions[bisect.bisect_right(functions, at) - 1]
                    builders[function] = names[value]

    tables = {}  # function -> [table address]
    for seg_offset, vaddr, filesz, _ in segments:
        words = struct.unpack_from(f"<{filesz // 4}I", data, seg_offset)
        for index, word in enumerate(words):
            if word in builders:
                tables.setdefault(word, []).append(vaddr + index * 4 - 4)
    result = []
    for function, name in sorted(builders.items(), key=lambda item: (item[1], item[0])):
        result.append((name, function, sorted(tables.get(function, []))))
    return result


def main():
    wanted = sys.argv[1:]
    for name, function, tables in classes():
        if wanted and not any(w in name for w in wanted):
            continue
        print(f"{name:40s} {function:08x}  " + " ".join(f"{t:08x}" for t in tables))


if __name__ == "__main__":
    main()

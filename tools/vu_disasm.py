#!/usr/bin/env python3
"""Disassemble VU microcode (a dump of VU1 micro memory, or any raw file).

usage: tools/vu_disasm.py <file> [start-address] [end-address]

Addresses are byte offsets into micro memory, as MSCAL and the VU1 trace print
them. Each line is one instruction pair: upper | lower. Get dumps with
PS2X_VU1_DUMP_CODE=<prefix> PS2X_VU1_TRACE=<secs>: the runtime writes
<prefix>.<n>.bin for each different program it runs.
"""
import struct
import sys

DEST = lambda i: "".join(c for c, bit in zip("xyzw", (8, 4, 2, 1)) if (i >> 21) & bit)
FT = lambda i: (i >> 16) & 31
FS = lambda i: (i >> 11) & 31
FD = lambda i: (i >> 6) & 31
BC = lambda i: "xyzw"[i & 3]
FSF = lambda i: "xyzw"[(i >> 21) & 3]
FTF = lambda i: "xyzw"[(i >> 23) & 3]


def s11(i):
    v = i & 0x7FF
    return v - 0x800 if v & 0x400 else v


def upper(i):
    op = i & 0x3F
    d, ft, fs, fd = DEST(i), FT(i), FS(i), FD(i)
    three = lambda name: f"{name}.{d} vf{fd}, vf{fs}, vf{ft}"
    bc = lambda name: f"{name}{BC(i)}.{d} vf{fd}, vf{fs}, vf{ft}{BC(i)}"
    special = lambda name, reg: f"{name}{reg}.{d} vf{fd}, vf{fs}, {reg.upper()}"
    if op < 0x1C:
        return bc(("add", "sub", "madd", "msub", "max", "mini", "mul")[op >> 2])
    table = {0x1C: special("mul", "q"), 0x1D: special("max", "i"), 0x1E: special("mul", "i"), 0x1F: special("mini", "i"),
             0x20: special("add", "q"), 0x21: special("madd", "q"), 0x22: special("add", "i"), 0x23: special("madd", "i"),
             0x24: special("sub", "q"), 0x25: special("msub", "q"), 0x26: special("sub", "i"), 0x27: special("msub", "i"),
             0x28: three("add"), 0x29: three("madd"), 0x2A: three("mul"), 0x2B: three("max"),
             0x2C: three("sub"), 0x2D: three("msub"), 0x2E: three("opmsub"), 0x2F: three("mini")}
    if op in table:
        return table[op]
    if op < 0x3C:
        return f"upper?{i:08x}"
    sp = (((i >> 6) & 0x1F) << 2) | (i & 3)
    acc_bc = lambda name: f"{name}a{BC(i)}.{d} ACC, vf{fs}, vf{ft}{BC(i)}"
    acc_sp = lambda name, reg: f"{name}a{reg}.{d} ACC, vf{fs}, {reg.upper()}"
    acc3 = lambda name: f"{name}a.{d} ACC, vf{fs}, vf{ft}"
    conv = lambda name: f"{name}.{d} vf{ft}, vf{fs}"
    if sp < 0x10:
        return acc_bc(("add", "sub", "madd", "msub")[sp >> 2])
    if 0x18 <= sp < 0x1C:
        return acc_bc("mul")
    table = {0x10: conv("itof0"), 0x11: conv("itof4"), 0x12: conv("itof12"), 0x13: conv("itof15"),
             0x14: conv("ftoi0"), 0x15: conv("ftoi4"), 0x16: conv("ftoi12"), 0x17: conv("ftoi15"),
             0x1C: acc_sp("mul", "q"), 0x1D: conv("abs"), 0x1E: acc_sp("mul", "i"), 0x1F: f"clipw.xyz vf{fs}, vf{ft}w",
             0x20: acc_sp("add", "q"), 0x21: acc_sp("madd", "q"), 0x22: acc_sp("add", "i"), 0x23: acc_sp("madd", "i"),
             0x24: acc_sp("sub", "q"), 0x25: acc_sp("msub", "q"), 0x26: acc_sp("sub", "i"), 0x27: acc_sp("msub", "i"),
             0x28: acc3("add"), 0x29: acc3("madd"), 0x2A: acc3("mul"), 0x2C: acc3("sub"), 0x2D: acc3("msub"),
             0x2E: acc3("opmul"), 0x2F: "nop"}
    return table.get(sp, f"upper?{i:08x}")


def lower(i, pc):
    op = i >> 25
    d, it, is_, id_ = DEST(i), FT(i), FS(i), FD(i)
    target = (pc + 8 + s11(i) * 8) & 0x3FFF
    imm15 = ((i >> 10) & 0x7800) | (i & 0x7FF)
    imm24 = i & 0xFFFFFF
    imm12 = ((i >> 10) & 0x800) | (i & 0x7FF)
    table = {
        0x00: f"lq.{d} vf{it}, {s11(i)}(vi{is_})", 0x01: f"sq.{d} vf{is_}, {s11(i)}(vi{it})",
        0x04: f"ilw.{d} vi{it}, {s11(i)}(vi{is_})", 0x05: f"isw.{d} vi{it}, {s11(i)}(vi{is_})",
        0x08: f"iaddiu vi{it}, vi{is_}, {imm15}", 0x09: f"isubiu vi{it}, vi{is_}, {imm15}",
        0x10: f"fceq vi1, 0x{imm24:06x}", 0x11: f"fcset 0x{imm24:06x}", 0x12: f"fcand vi1, 0x{imm24:06x}",
        0x13: f"fcor vi1, 0x{imm24:06x}", 0x14: f"fseq vi{it}, 0x{imm12:03x}", 0x15: f"fsset 0x{imm12:03x}",
        0x16: f"fsand vi{it}, 0x{imm12:03x}", 0x17: f"fsor vi{it}, 0x{imm12:03x}",
        0x18: f"fmeq vi{it}, vi{is_}", 0x1A: f"fmand vi{it}, vi{is_}", 0x1B: f"fmor vi{it}, vi{is_}",
        0x1C: f"fcget vi{it}",
        0x20: f"b 0x{target:x}", 0x21: f"bal vi{it}, 0x{target:x}", 0x24: f"jr vi{is_}", 0x25: f"jalr vi{it}, vi{is_}",
        0x28: f"ibeq vi{it}, vi{is_}, 0x{target:x}", 0x29: f"ibne vi{it}, vi{is_}, 0x{target:x}",
        0x2C: f"ibltz vi{is_}, 0x{target:x}", 0x2D: f"ibgtz vi{is_}, 0x{target:x}",
        0x2E: f"iblez vi{is_}, 0x{target:x}", 0x2F: f"ibgez vi{is_}, 0x{target:x}",
    }
    if op in table:
        return table[op]
    if op != 0x40:
        return f"lower?{i:08x}"
    fn = i & 0x3F
    imm5 = (i >> 6) & 0x1F
    imm5 = imm5 - 32 if imm5 & 0x10 else imm5
    table = {0x30: f"iadd vi{id_}, vi{is_}, vi{it}", 0x31: f"isub vi{id_}, vi{is_}, vi{it}",
             0x32: f"iaddi vi{it}, vi{is_}, {imm5}", 0x34: f"iand vi{id_}, vi{is_}, vi{it}",
             0x35: f"ior vi{id_}, vi{is_}, vi{it}"}
    if fn in table:
        return table[fn]
    if fn < 0x3C:
        return f"lower?{i:08x}"
    sp = (((i >> 6) & 0x1F) << 2) | (i & 3)
    table = {
        0x30: f"move.{d} vf{it}, vf{is_}", 0x31: f"mr32.{d} vf{it}, vf{is_}",
        0x34: f"lqi.{d} vf{it}, (vi{is_}++)", 0x35: f"sqi.{d} vf{is_}, (vi{it}++)",
        0x36: f"lqd.{d} vf{it}, (--vi{is_})", 0x37: f"sqd.{d} vf{is_}, (--vi{it})",
        0x38: f"div Q, vf{is_}{FSF(i)}, vf{it}{FTF(i)}", 0x39: f"sqrt Q, vf{it}{FTF(i)}",
        0x3A: f"rsqrt Q, vf{is_}{FSF(i)}, vf{it}{FTF(i)}", 0x3B: "waitq",
        0x3C: f"mtir vi{it}, vf{is_}{FSF(i)}", 0x3D: f"mfir.{d} vf{it}, vi{is_}",
        0x3E: f"ilwr.{d} vi{it}, (vi{is_})", 0x3F: f"iswr.{d} vi{it}, (vi{is_})",
        0x40: f"rnext.{d} vf{it}, R", 0x41: f"rget.{d} vf{it}, R", 0x42: f"rinit R, vf{is_}{FSF(i)}",
        0x43: f"rxor R, vf{is_}{FSF(i)}", 0x64: f"mfp.{d} vf{it}, P", 0x68: f"xtop vi{it}", 0x69: f"xitop vi{it}",
        0x6C: f"xgkick vi{is_}", 0x70: f"esadd P, vf{is_}", 0x71: f"ersadd P, vf{is_}", 0x72: f"eleng P, vf{is_}",
        0x73: f"erleng P, vf{is_}", 0x74: f"eatanxy P, vf{is_}", 0x75: f"eatanxz P, vf{is_}", 0x76: f"esum P, vf{is_}",
        0x78: f"esqrt P, vf{is_}{FSF(i)}", 0x79: f"ersqrt P, vf{is_}{FSF(i)}", 0x7A: f"ercpr P, vf{is_}{FSF(i)}",
        0x7B: "waitp", 0x7C: f"esin P, vf{is_}{FSF(i)}", 0x7D: f"eatan P, vf{is_}{FSF(i)}", 0x7E: f"eexp P, vf{is_}{FSF(i)}",
    }
    return table.get(sp, f"lower?{i:08x}")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    data = open(sys.argv[1], "rb").read()
    start = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0
    end = int(sys.argv[3], 0) if len(sys.argv) > 3 else len(data)
    for pc in range(start & ~7, min(end, len(data) - 7), 8):
        lo, up = struct.unpack_from("<II", data, pc)
        if lo == 0 and up == 0:
            continue
        flags = "".join(c for c, bit in zip("IEMDT", (31, 30, 29, 28, 27)) if (up >> bit) & 1)
        if (up >> 31) & 1:
            low_text = f"loi {struct.unpack('<f', struct.pack('<I', lo))[0]:g}"
        elif lo == 0x8000033C:
            low_text = "nop"
        else:
            low_text = lower(lo, pc)
        print(f"{pc:04x}: {upper(up):<34} | {low_text:<30} {('[' + flags + ']') if flags else ''}")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Summarise the geometry VU1 kicked to the GS in one frame.

Run the game with PS2X_VU1_TRACE=<secs>:<count> PS2X_VU1_TRACE_KICKS=1 and feed
the log to this script. It decodes the PATH1 packets, picks the vblank with the
most vertices, prints where those vertices are (screen position, depth, fog,
colour) and draws two views of them:

  screen   as the GS would place them (window coordinates, 640x448)
  top      from above in camera space: x across, distance (w = 1/Q) up

usage: tools/kicks_report.py [log] [out.png] [focal-length]
"""
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
args = sys.argv[1:] + [None] * 3
log_path = Path(args[0] or ROOT / "work/kicks.log")
out_path = Path(args[1] or ROOT / "work/kicks.png")
FOCAL = float(args[2] or 632.8)  # screen units per unit of x/w, from the view-screen matrix


def as_float(word):
    return struct.unpack("<f", struct.pack("<I", word))[0]


def decode(qwords, vertices, registers):
    """Walk the GIF tags of one packet (PACKED and REGLIST enough for PATH1)."""
    i = 0
    prim = None
    st = (0.0, 0.0, 1.0)
    rgba = (0, 0, 0, 0)
    while i < len(qwords):
        w0, w1, w2, w3 = qwords[i]
        i += 1
        nloop = w0 & 0x7FFF
        eop = (w0 >> 15) & 1
        pre = (w1 >> 14) & 1
        flg = (w1 >> 26) & 3
        nreg = (w1 >> 28) & 0xF or 16
        regs = [((w2 | (w3 << 32)) >> (4 * n)) & 0xF for n in range(nreg)]
        if pre:
            prim = (w1 >> 15) & 0x7FF
        if flg == 0:
            for _ in range(nloop):
                for reg in regs:
                    if i >= len(qwords):
                        return
                    d0, d1, d2, d3 = qwords[i]
                    i += 1
                    if reg == 0x0:
                        prim = d0 & 0x7FF
                    elif reg == 0x1:
                        rgba = (d0 & 0xFF, d1 & 0xFF, d2 & 0xFF, d3 & 0xFF)
                    elif reg == 0x2:
                        st = (as_float(d0), as_float(d1), as_float(d2))
                    elif reg in (0x4, 0xC):
                        vertices.append(dict(x=d0 & 0xFFFF, y=d1 & 0xFFFF, z=(d2 >> 4) & 0xFFFFFF,
                                             f=(d3 >> 4) & 0xFF, adc=(d3 >> 15) & 1 or reg == 0xC,
                                             q=st[2], rgba=rgba, prim=prim))
                    elif reg in (0x5, 0xD):
                        vertices.append(dict(x=d0 & 0xFFFF, y=d1 & 0xFFFF, z=d2, f=None,
                                             adc=(d3 >> 15) & 1 or reg == 0xD,
                                             q=st[2], rgba=rgba, prim=prim))
                    elif reg == 0xE:
                        registers[d2 & 0xFF] = d0 | (d1 << 32)
                        if (d2 & 0xFF) == 0:
                            prim = d0 & 0x7FF
        elif flg == 1:
            i += (nloop * nreg + 1) // 2
        else:
            i += nloop
        if eop:
            return


frames = defaultdict(lambda: dict(vertices=[], registers={}, runs=0, kicks=0))
tick = 0
packet = None
for line in log_path.open(errors="ignore"):
    if not line.startswith("[vu1]"):
        continue
    if line.startswith("[vu1] MSC"):
        if packet:
            decode(packet, frames[tick]["vertices"], frames[tick]["registers"])
            packet = None
        tick = int(line.split("tick=")[1].split()[0])
        frames[tick]["runs"] += 1
    elif line.startswith("[vu1] xgkick"):
        if packet:
            decode(packet, frames[tick]["vertices"], frames[tick]["registers"])
        packet = []
        frames[tick]["kicks"] += 1
    elif line.startswith("[vu1] o ") and packet is not None:
        packet.append(tuple(int(w, 16) for w in line.split()[2:6]))
if packet:
    decode(packet, frames[tick]["vertices"], frames[tick]["registers"])

if not frames:
    sys.exit(f"no VU1 kicks in {log_path}")

for t in sorted(frames):
    f = frames[t]
    print(f"tick {t}: {f['runs']} VU1 runs, {f['kicks']} kicks, {len(f['vertices'])} vertices")
tick, frame = max(frames.items(), key=lambda kv: len(kv[1]["vertices"]))
verts = frame["vertices"]
print(f"\nusing tick {tick} ({tick / 59.94:.2f}s): {len(verts)} vertices")

xyoffset = frame["registers"].get(0x18, 0)
ofx, ofy = (xyoffset & 0xFFFF) / 16.0, ((xyoffset >> 32) & 0xFFFF) / 16.0
print(f"XYOFFSET_1 = ({ofx:.1f}, {ofy:.1f})" if xyoffset else "XYOFFSET_1 not set in these packets; assuming (1728, 1824)")
if not xyoffset:
    ofx, ofy = 1728.0, 1824.0


def histogram(title, values, edges, fmt="{:g}"):
    counts = Counter()
    for v in values:
        for lo, hi in zip(edges, edges[1:]):
            if lo <= v < hi:
                counts[lo] += 1
                break
    total = max(1, len(values))
    print(title)
    for lo, hi in zip(edges, edges[1:]):
        if counts[lo]:
            print(f"  {fmt.format(lo):>9} .. {fmt.format(hi):<9} {counts[lo]:7d}  {100 * counts[lo] / total:5.1f}%")


w = [1.0 / v["q"] for v in verts if v["q"] and abs(v["q"]) > 1e-30]
histogram("distance from the camera (w = 1/Q):", w,
          [-1e30, 0, 50, 100, 200, 400, 800, 1600, 3200, 6400, 12800, 25600, 1e30])
histogram("fog coefficient F (0 = all fog, 255 = none):", [v["f"] for v in verts if v["f"] is not None],
          [0, 1, 64, 128, 192, 255, 256])
histogram("vertex brightness max(R,G,B):", [max(v["rgba"][:3]) for v in verts], [0, 1, 32, 64, 128, 192, 256])
histogram("depth Z:", [v["z"] for v in verts], [0, 1, 16, 256, 4096, 65536, 1 << 20, 1 << 24, 1 << 32])
on_screen = sum(1 for v in verts if 0 <= v["x"] / 16 - ofx < 640 and 0 <= v["y"] / 16 - ofy < 448)
print(f"on screen: {on_screen} of {len(verts)}; not drawn (ADC): {sum(1 for v in verts if v['adc'])}")
print("primitive types:", dict(Counter((v["prim"] or 0) & 7 for v in verts)))

# --- pictures ---------------------------------------------------------------
W, H = 640, 448
sheet = Image.new("RGB", (W * 2 + 30, H + 40), (24, 24, 24))
draw = ImageDraw.Draw(sheet)
screen = Image.new("RGB", (W, H), (0, 0, 0))
top = Image.new("RGB", (W, H), (0, 0, 0))
sp, tp = screen.load(), top.load()
finite_w = sorted(x for x in w if 0 < x < 1e9)
far = finite_w[int(len(finite_w) * 0.98)] if finite_w else 1.0
for v in verts:
    q = v["q"]
    dist = 1.0 / q if q and abs(q) > 1e-30 else 0.0
    shade = max(40, 255 - int(215 * min(1.0, max(0.0, dist / far))))
    colour = (shade, shade, 255 - shade // 2) if not v["adc"] else (shade, 60, 60)
    x, y = int(v["x"] / 16 - ofx), int(v["y"] / 16 - ofy)
    if 0 <= x < W and 0 <= y < H:
        sp[x, y] = colour
    if dist > 0:
        cam_x = (v["x"] / 16 - 2048.0) * dist / FOCAL
        tx = int(W / 2 + cam_x / far * (H - 20))
        ty = int(H - 10 - dist / far * (H - 20))
        if 0 <= tx < W and 0 <= ty < H:
            tp[tx, ty] = colour
sheet.paste(screen, (10, 30))
sheet.paste(top, (W + 20, 30))
draw.text((10, 8), f"screen ({on_screen} vertices on screen)", fill=(255, 255, 0))
draw.text((W + 20, 8), f"top view, camera at bottom centre, far edge = {far:.0f} units", fill=(255, 255, 0))
sheet.save(out_path)
print(f"wrote {out_path}")

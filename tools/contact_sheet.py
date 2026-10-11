#!/usr/bin/env python3
"""Tile the frames dumped by tools/run_test.sh into one labelled image.

usage: tools/contact_sheet.py [frames_dir] [out.png] [columns]
Each tile is labelled with its emulated time (taken from the file name).
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
frames_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "work/frames"
out = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "work/sheet.png"
columns = int(sys.argv[3]) if len(sys.argv) > 3 else 5

frames = sorted(frames_dir.glob("f_*.png"))
if not frames:
    sys.exit(f"no frames in {frames_dir}")
tile_w, tile_h = 320, 224
rows = (len(frames) + columns - 1) // columns
sheet = Image.new("RGB", (columns * tile_w, rows * tile_h), "black")
draw = ImageDraw.Draw(sheet)
for i, path in enumerate(frames):
    tile = Image.open(path).convert("RGB").resize((tile_w, tile_h))
    x, y = (i % columns) * tile_w, (i // columns) * tile_h
    sheet.paste(tile, (x, y))
    label = path.stem[2:].lstrip("0") or "0"
    draw.rectangle((x, y, x + 8 + 7 * len(label), y + 14), fill="black")
    draw.text((x + 3, y + 1), f"{label}s", fill="yellow")
sheet.save(out)
print(f"{len(frames)} frames -> {out}")

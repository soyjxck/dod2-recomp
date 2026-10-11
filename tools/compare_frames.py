#!/usr/bin/env python3
"""Compare the frame dumps of two test runs.

usage: tools/compare_frames.py <dir-a> <dir-b> [threshold]

For every frame both runs saved (same file name = same emulated time): how
many pixels differ by more than `threshold` (default 8) on any channel, and
the largest difference. Runs of the same build differ by a handful of pixels
on animated screens; a rendering change shows up as thousands.
"""
import sys
from pathlib import Path

from PIL import Image, ImageChops


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    a, b = Path(sys.argv[1]), Path(sys.argv[2])
    threshold = int(sys.argv[3]) if len(sys.argv) > 3 else 8
    names = sorted(p.name for p in a.glob("*.png") if (b / p.name).exists())
    if not names:
        sys.exit(f"no frames in common between {a} and {b}")
    worst = 0
    for name in names:
        one = Image.open(a / name).convert("RGB")
        two = Image.open(b / name).convert("RGB")
        if one.size != two.size:
            print(f"{name}: sizes differ {one.size} vs {two.size}")
            worst = max(worst, one.size[0] * one.size[1])
            continue
        diff = ImageChops.difference(one, two)
        largest = max(high for _, high in diff.getextrema())
        # Per pixel, the largest channel difference.
        r, g, bl = diff.split()
        peak = ImageChops.lighter(ImageChops.lighter(r, g), bl)
        histogram = peak.histogram()
        over = sum(histogram[threshold + 1:])
        any_diff = sum(histogram[1:])
        worst = max(worst, over)
        print(f"{name}: {over} pixels over {threshold} ({any_diff} differ at all, largest difference {largest})")
    sys.exit(1 if worst > 0 else 0)


if __name__ == "__main__":
    main()

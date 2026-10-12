#!/usr/bin/env python3
"""Draw the application icon (an original design, no game artwork).

    python tools/make_icon.py src/res/app.ico [preview.png]

A blue dragon's eye on a dark rounded square, drawn at 1024 px and scaled
down, written as an .ico with 256, 128, 64, 48, 32 and 16 pixel sizes (needs
Pillow). src/res/app.rc embeds src/res/app.ico as the Windows executable's
icon, which the game's and the setup's windows show too.
"""
import math
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

S = 1024


def almond(cx, cy, width, upper, lower, tilt, power=0.8, steps=96):
    """A pointed oval: `upper` and `lower` are its heights above and below the
    long axis, which is turned by `tilt` radians."""
    top, bottom = [], []
    for i in range(steps + 1):
        t = i / steps
        x = (t - 0.5) * width
        swell = math.sin(math.pi * t) ** power
        top.append((x, -upper * swell))
        bottom.append((x, lower * swell))
    ca, sa = math.cos(tilt), math.sin(tilt)
    return [(cx + x * ca - y * sa, cy + x * sa + y * ca) for x, y in top + bottom[::-1]]


def render():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((24, 24, S - 24, S - 24), radius=190, fill=(18, 14, 20, 255))
    cx = cy = S // 2
    tilt = math.radians(-9)

    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(glow).polygon(almond(cx, cy, 860, 300, 260, tilt), fill=(30, 36, 150, 150))
    im = Image.alpha_composite(im, glow.filter(ImageFilter.GaussianBlur(55)))

    # The eye: a dark rim, the blue of the eye inside it.
    d = ImageDraw.Draw(im)
    d.polygon(almond(cx, cy, 800, 262, 222, tilt), fill=(18, 16, 70, 255))
    eye = almond(cx, cy, 740, 226, 188, tilt)
    d.polygon(eye, fill=(32, 36, 150, 255))

    # The iris and what is in it only show inside the eye.
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).polygon(eye, fill=255)
    iris = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    idraw = ImageDraw.Draw(iris)
    for radius, colour in ((250, (38, 43, 176, 255)), (212, (50, 58, 212, 255)), (150, (92, 106, 236, 255)),
                           (96, (140, 171, 248, 255))):
        idraw.ellipse((cx - radius, cy - radius, cx + radius, cy + radius), fill=colour)
    for k in range(28):  # fine rays, as an iris has
        angle = 2 * math.pi * k / 28
        idraw.line((cx + 70 * math.cos(angle), cy + 70 * math.sin(angle), cx + 236 * math.cos(angle),
                    cy + 236 * math.sin(angle)), fill=(30, 34, 150, 120), width=7)
    idraw.polygon(almond(cx, cy, 440, 54, 54, math.radians(90) + tilt * 0.4, power=0.7), fill=(14, 8, 12, 255))
    iris.putalpha(ImageChops.multiply(iris.getchannel("A"), mask))
    im = Image.alpha_composite(im, iris)

    # The lid's shadow along the top, and a small light in the eye.
    shade = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sdraw = ImageDraw.Draw(shade)
    sdraw.polygon(almond(cx, cy - 150, 780, 150, 70, tilt), fill=(10, 4, 8, 150))
    shade = shade.filter(ImageFilter.GaussianBlur(26))
    shade.putalpha(ImageChops.multiply(shade.getchannel("A"), mask))
    im = Image.alpha_composite(im, shade)
    d = ImageDraw.Draw(im)
    d.ellipse((cx - 122, cy - 96, cx - 66, cy - 40), fill=(232, 240, 255, 235))
    return im


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    im = render()
    sizes = [(s, s) for s in (256, 128, 64, 48, 32, 16)]
    im.resize((256, 256), Image.LANCZOS).save(sys.argv[1], format="ICO", sizes=sizes)
    if len(sys.argv) > 2:
        im.resize((256, 256), Image.LANCZOS).save(sys.argv[2])
    print(f"{sys.argv[1]}: {', '.join(str(s[0]) for s in sizes)} px")
    return 0


if __name__ == "__main__":
    sys.exit(main())

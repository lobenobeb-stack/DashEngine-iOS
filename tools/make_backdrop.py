#!/usr/bin/env python3
"""Generate Content/DashLaunchArt/Backdrop.png.

Original procedural artwork in the DashDeck palette (navy/sky/lime from
Source/DashEngine/Private/DashDeckCore.h): a deep-navy landscape gradient
with abstract speed lines and rings on the right side, leaving the left
third dark for the launcher text the deck draws over it. No third-party
or game artwork is used, so the result is safe to commit and ship.

Usage: python3 tools/make_backdrop.py [--out PATH]   (requires Pillow)
"""

import argparse
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

WIDTH, HEIGHT = 1792, 828  # 2x the deck's 896x414 landscape canvas
NAVY = (4, 22, 51)
DARK = (2, 13, 36)
SKY = (84, 228, 255)
LIME = (222, 255, 70)
BLUE = (18, 99, 236)
CORAL = (255, 101, 112)


def lerp(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        default=str(Path(__file__).resolve().parent.parent
                    / "Content/DashLaunchArt/Backdrop.png"),
    )
    args = parser.parse_args()

    img = Image.new("RGB", (WIDTH, HEIGHT), DARK)
    px = img.load()
    for y in range(HEIGHT):
        for x in range(WIDTH):
            t = (x / WIDTH) * 0.65 + (1 - y / HEIGHT) * 0.35
            px[x, y] = lerp(DARK, NAVY, min(t, 1.0))

    glow = Image.new("RGB", (WIDTH, HEIGHT), (0, 0, 0))
    gd = ImageDraw.Draw(glow)
    # Soft blue glow behind the ring cluster on the right.
    gd.ellipse([WIDTH * 0.52, -HEIGHT * 0.45, WIDTH * 1.12, HEIGHT * 0.95],
               fill=(10, 45, 110))
    gd.ellipse([WIDTH * 0.62, -HEIGHT * 0.25, WIDTH * 1.02, HEIGHT * 0.75],
               fill=(8, 60, 130))
    img = Image.blend(img, Image.blend(img, glow, 0.55), 0.6)

    draw = ImageDraw.Draw(img, "RGBA")
    rng = random.Random(13)

    # Speed lines sweeping in from the right, kept clear of the text side.
    for i in range(46):
        y = rng.uniform(0, HEIGHT)
        length = rng.uniform(140, 620)
        x2 = rng.uniform(WIDTH * 0.55, WIDTH * 1.02)
        x1 = x2 - length
        color = SKY if i % 5 else LIME
        alpha = rng.randint(28, 120)
        width = rng.choice([2, 3, 3, 4, 6])
        draw.line([x1, y, x2, y - length * 0.06], fill=color + (alpha,), width=width)

    # Abstract rings (original geometry, no game art).
    rings = [
        (WIDTH * 0.80, HEIGHT * 0.40, 215, SKY, 150, 10),
        (WIDTH * 0.80, HEIGHT * 0.40, 168, LIME, 110, 5),
        (WIDTH * 0.63, HEIGHT * 0.68, 92, CORAL, 120, 7),
        (WIDTH * 0.94, HEIGHT * 0.78, 128, BLUE, 160, 12),
        (WIDTH * 0.58, HEIGHT * 0.22, 54, SKY, 100, 5),
    ]
    for cx, cy, r, color, alpha, width in rings:
        draw.ellipse([cx - r, cy - r, cx + r, cy + r],
                     outline=color + (alpha,), width=width)

    # Diagonal accent slashes echoing the deck's home-screen marks.
    for i, color in enumerate([SKY, SKY, LIME]):
        x = WIDTH * 0.545 + i * 34
        draw.line([x, HEIGHT * 0.86, x + 30, HEIGHT * 0.74],
                  fill=color + (220,), width=11)

    # Fine starfield/sparkle dots, denser toward the top right.
    for _ in range(260):
        x = rng.uniform(WIDTH * 0.34, WIDTH)
        y = rng.uniform(0, HEIGHT * 0.85)
        r = rng.choice([1, 1, 2])
        draw.ellipse([x - r, y - r, x + r, y + r],
                     fill=(204, 236, 255, rng.randint(40, 160)))

    # Darken the left third so launcher text stays readable over the art,
    # matching the fade DashDeckCore::paint draws at runtime.
    fade = Image.new("L", (WIDTH, 1))
    for x in range(WIDTH):
        t = max(0.0, 1.0 - x / (WIDTH * 0.42))
        fade.putpixel((x, 0), round(200 * t * t))
    fade = fade.resize((WIDTH, HEIGHT))
    img = Image.composite(Image.new("RGB", (WIDTH, HEIGHT), DARK), img, fade)

    img = img.filter(ImageFilter.GaussianBlur(0.6))
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    img.save(out, "PNG", optimize=True)
    print(f"wrote {out} ({WIDTH}x{HEIGHT})")


if __name__ == "__main__":
    main()

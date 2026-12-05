#!/usr/bin/env python3
"""Bake the bundled English interface atlas from the four licensed font faces."""
import argparse
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("output", type=Path)
parser.add_argument("fonts", type=Path, nargs=4)
args = parser.parse_args()
size = 48
cell = 62
width, height = 1024, 24 * cell
atlas = Image.new("L", (width, height))
draw = ImageDraw.Draw(atlas)
index = []
for face, path in enumerate(args.fonts):
    font = ImageFont.truetype(str(path), size)
    for code in range(32, 127):
        x = ((code - 32) % 16) * cell + 3
        baseline = (face * 6 + (code - 32) // 16) * cell + 47
        letter = chr(code)
        left, top, right, bottom = font.getbbox(letter, anchor="ls")
        draw.text((x, baseline), letter, font=font, fill=255, anchor="ls")
        index.append((face, code, x + left, baseline + top, right - left, bottom - top,
                      left, top, round(font.getlength(letter), 3)))
atlas.save(args.output / "type.pgm")
with (args.output / "type.txt").open("w", encoding="ascii", newline="\n") as f:
    print(width, height, size, file=f)
    for entry in index:
        print(*entry, file=f)

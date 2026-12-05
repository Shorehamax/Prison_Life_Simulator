"""Assemble the three licensed 1k surface scans and an outdoor outlook into the renderer's atlas."""
import sys
from pathlib import Path
from PIL import Image, ImageOps

source, output = map(Path, sys.argv[1:3])
atlas = Image.new("RGB", (2048, 2048))
for index, name in enumerate(("plastered_wall_02", "concrete_floor_02", "wood_floor_worn")):
    image = Image.open(source / (name + ".jpg")).convert("RGB").resize((1024, 1024), Image.Resampling.LANCZOS)
    atlas.paste(ImageOps.autocontrast(image, cutoff=.5), (index % 2 * 1024, index // 2 * 1024))
panorama = Image.open(source / "outlook.jpg").convert("RGB")
w, h = panorama.size
outlook = panorama.crop((int(w*.16), int(h*.36), int(w*.34), int(h*.55)))
atlas.paste(outlook.resize((1024, 1024), Image.Resampling.LANCZOS), (1024, 1024))
atlas.save(output, "PPM")

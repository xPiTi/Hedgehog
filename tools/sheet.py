"""Combine PPM frames into one enlarged contact sheet: sheet.py <dir> <out.png> [scale] [columns] [name-filter...]"""
import sys
from pathlib import Path
from PIL import Image

src, out = Path(sys.argv[1]), sys.argv[2]
scale = int(sys.argv[3]) if len(sys.argv) > 3 else 2
cols = int(sys.argv[4]) if len(sys.argv) > 4 else 3
want = sys.argv[5:]
files = [f for f in sorted(src.glob("*.ppm")) if not want or any(w in f.stem for w in want)]
w, h = 240 * scale + 6, 135 * scale + 6
sheet = Image.new("RGB", (w * cols, h * ((len(files) + cols - 1) // cols)), "black")
for i, f in enumerate(files):
    im = Image.open(f).resize((240 * scale, 135 * scale), Image.NEAREST)
    sheet.paste(im, (i % cols * w, i // cols * h))
sheet.save(out)

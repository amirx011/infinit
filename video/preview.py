"""Render review stills: python3 video/preview.py 0 45 180 ... [--out DIR]"""
import argparse
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import film  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("frames", nargs="+", type=int)
ap.add_argument("--out", default="/tmp/opencode/stills")
ap.add_argument("--scale", type=float, default=1.0)
a = ap.parse_args()
out = Path(a.out)
out.mkdir(parents=True, exist_ok=True)
for f in a.frames:
    arr = film.scene(f / film.FPS, f)
    im = Image.fromarray(arr)
    if a.scale != 1.0:
        im = im.resize((round(1920 * a.scale), round(1080 * a.scale)), Image.LANCZOS)
    p = out / f"f{f:04d}.png"
    im.save(p)
    print(p)

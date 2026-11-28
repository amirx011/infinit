"""Deterministic strokes -> image renderer (pure PIL, no Cairo).

The parameters here are the ones the C++ port must reproduce; keep the
algorithm small and free of platform-dependent drawing calls.
"""

from __future__ import annotations

import numpy as np
from PIL import Image, ImageDraw

from inkml import Ink

SUPERSAMPLE = 3
TARGET_HEIGHT = 128
MAX_WIDTH = 1024
MARGIN = 12
STROKE_WIDTH = 3.0


def _stroke_points(stroke: np.ndarray) -> list[tuple[float, float]]:
    return [(float(x), float(y)) for x, y, _ in stroke.T]


def render_ink(
    ink: Ink,
    *,
    target_height: int = TARGET_HEIGHT,
    max_width: int = MAX_WIDTH,
    margin: int = MARGIN,
    stroke_width: float = STROKE_WIDTH,
) -> Image.Image:
    strokes = [s for s in ink.strokes if s.shape[1] >= 2]
    if not strokes:
        return Image.new("L", (target_height, target_height), 255)

    all_pts = np.concatenate([s[:2].T for s in strokes], axis=0)
    xmin, ymin = all_pts.min(axis=0)
    xmax, ymax = all_pts.max(axis=0)
    w = max(xmax - xmin, 1.0)
    h = max(ymax - ymin, 1.0)

    scale = target_height / h
    if w * scale > max_width:
        scale = max_width / w

    # Supersample so the downscale gives clean antialiased edges.
    ss = SUPERSAMPLE
    out_w = int(round(w * scale)) + 2 * margin
    out_h = int(round(h * scale)) + 2 * margin
    canvas = Image.new("L", (out_w * ss, out_h * ss), 255)
    draw = ImageDraw.Draw(canvas)

    width = max(1, int(round(stroke_width * ss)))
    for stroke in strokes:
        pts = [
            ((x - xmin) * scale * ss + margin * ss, (y - ymin) * scale * ss + margin * ss)
            for x, y in _stroke_points(stroke)
        ]
        if len(pts) == 1:
            x, y = pts[0]
            r = width / 2
            draw.ellipse((x - r, y - r, x + r, y + r), fill=0)
        else:
            draw.line(pts, fill=0, width=width, joint="curve")

    img = canvas.resize((out_w, out_h), Image.LANCZOS)
    return img

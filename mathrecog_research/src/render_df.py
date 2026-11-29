"""Deterministic distance-field stroke renderer (numpy reference).

This is the renderer the C++ module must reproduce bit-for-bit (within a small
pixel tolerance). It replaces the PIL polyline renderer for the shipping path
because PIL's line rasteriser cannot be reproduced outside Cairo/PIL:

- every pixel gets a coverage value from its distance to the nearest stroke
  segment: ``clamp(half_width + 0.5 - distance, 0, 1)``
- strokes are polylines, round caps/joins fall out of the distance field
- the expression is scaled to a target height (aspect kept, width capped),
  padded by a margin, and the result is a float32 tensor in [0, 1] with
  ``1 - ink`` polarity handled by the caller.

The output is the grayscale field in float64 (0 = black ink, 1 = white paper),
so the existing evaluation code keeps working and the C++ port can match it
exactly.
"""

from __future__ import annotations

import numpy as np
from PIL import Image

from inkml import Ink

TARGET_HEIGHT = 128
MAX_WIDTH = 1024
MARGIN = 12
STROKE_WIDTH = 3.0


def _segments(strokes: list[np.ndarray]) -> tuple[np.ndarray, np.ndarray]:
    """All stroke segments as (n, 2, 2) plus single points as (m, 2)."""
    segs: list[tuple[np.ndarray, np.ndarray]] = []
    dots: list[np.ndarray] = []
    for stroke in strokes:
        pts = stroke[:2].T.astype(np.float64)
        if len(pts) == 1:
            dots.append(pts[0])
            continue
        segs.append(np.stack([pts[:-1], pts[1:]], axis=1))
    seg = np.concatenate(segs, axis=0) if segs else np.zeros((0, 2, 2))
    dot = np.stack(dots, axis=0) if dots else np.zeros((0, 2))
    return seg, dot


def render_field(
    ink: Ink,
    *,
    target_height: int = TARGET_HEIGHT,
    max_width: int = MAX_WIDTH,
    margin: int = MARGIN,
    stroke_width: float = STROKE_WIDTH,
) -> np.ndarray:
    strokes = [s for s in ink.strokes if s.shape[1] >= 2]
    if not strokes:
        return np.ones((target_height, target_height), dtype=np.float32)

    all_pts = np.concatenate([s[:2].T for s in strokes], axis=0).astype(np.float64)
    xmin, ymin = all_pts.min(axis=0)
    xmax, ymax = all_pts.max(axis=0)
    w = max(xmax - xmin, 1.0)
    h = max(ymax - ymin, 1.0)

    scale = target_height / h
    if w * scale > max_width:
        scale = max_width / w

    out_w = int(round(w * scale)) + 2 * margin
    out_h = int(round(h * scale)) + 2 * margin

    seg, dot = _segments(strokes)
    if len(seg):
        a = (seg[:, 0, :] - [xmin, ymin]) * scale + margin
        b = (seg[:, 1, :] - [xmin, ymin]) * scale + margin
    else:
        a = np.zeros((0, 2))
        b = np.zeros((0, 2))
    if len(dot):
        d = (dot - [xmin, ymin]) * scale + margin
    else:
        d = np.zeros((0, 2))

    # Pixel centres in image coordinates.
    ys = np.arange(out_h, dtype=np.float64) + 0.5
    xs = np.arange(out_w, dtype=np.float64) + 0.5
    half = stroke_width / 2.0

    dist = np.full((out_h, out_w), np.inf, dtype=np.float64)
    if len(seg):
        # Bounding box per segment keeps the work proportional to the ink.
        reach = half + 1.5
        for (ax, ay), (bx, by) in zip(a, b):
            x0 = max(0, int(np.floor(min(ax, bx) - reach)))
            x1 = min(out_w, int(np.ceil(max(ax, bx) + reach)) + 1)
            y0 = max(0, int(np.floor(min(ay, by) - reach)))
            y1 = min(out_h, int(np.ceil(max(ay, by) + reach)) + 1)
            if x1 <= x0 or y1 <= y0:
                continue
            px = xs[x0:x1][None, :] - ax
            py = ys[y0:y1][:, None] - ay
            dx = bx - ax
            dy = by - ay
            length2 = dx * dx + dy * dy
            if length2 <= 1e-12:
                t = np.zeros_like(px)
            else:
                t = np.clip((px * dx + py * dy) / length2, 0.0, 1.0)
            qx = px - t * dx
            qy = py - t * dy
            d2 = np.sqrt(qx * qx + qy * qy)
            np.minimum(dist[y0:y1, x0:x1], d2, out=dist[y0:y1, x0:x1])

    if len(d):
        reach = half + 1.5
        for cx, cy in d:
            x0 = max(0, int(np.floor(cx - reach)))
            x1 = min(out_w, int(np.ceil(cx + reach)) + 1)
            y0 = max(0, int(np.floor(cy - reach)))
            y1 = min(out_h, int(np.ceil(cy + reach)) + 1)
            if x1 <= x0 or y1 <= y0:
                continue
            d2 = np.hypot(xs[x0:x1][None, :] - cx, ys[y0:y1][:, None] - cy)
            np.minimum(dist[y0:y1, x0:x1], d2, out=dist[y0:y1, x0:x1])

    coverage = np.clip(half + 0.5 - dist, 0.0, 1.0)
    # float64, like the C++ port: the only rounding is the final cast to uint8.
    # Returning float32 here rounds twice (field, then field*255) and a handful
    # of pixels land one level apart from the C++ renderer.
    return 1.0 - coverage


def render_image(ink: Ink, **kwargs) -> Image.Image:
    field = render_field(ink, **kwargs)
    return Image.fromarray(np.clip(field * 255.0 + 0.5, 0, 255).astype(np.uint8), mode="L")

"""Model preprocessing, defined so that Python and C++ agree bit for bit.

The published pix2text-mfr pipeline resizes with PIL's BICUBIC and scales to
[-1, 1].  PIL's resampler uses fixed-point coefficients that cannot be
reproduced outside PIL, so this module defines the resampler explicitly:

- Catmull-Rom cubic (a = -0.5), half-pixel centres, edge clamping
- four taps per output position, accumulated left to right in float64
- the /255 and the [-1, 1] scaling happen after resampling, not before

The C++ implementation in recognizer/src/preprocess.cpp performs the same
operations in the same order, so the two produce identical float32 tensors.
That is what makes the golden test meaningful.
"""

from __future__ import annotations

import numpy as np

SIZE = 384


def _taps(out_size: int, in_size: int) -> tuple[np.ndarray, np.ndarray]:
    """(out_size, 4) source indices and weights, in accumulation order."""
    scale = in_size / out_size
    idx = np.zeros((out_size, 4), dtype=np.int64)
    weight = np.zeros((out_size, 4), dtype=np.float64)
    for i in range(out_size):
        centre = (i + 0.5) * scale - 0.5
        base = int(np.floor(centre))
        total = 0.0
        taps = []
        for k in range(4):
            src = base - 1 + k
            x = abs(centre - src)
            if x <= 1.0:
                c = 1.5 * x**3 - 2.5 * x**2 + 1.0
            elif x < 2.0:
                c = -0.5 * x**3 + 2.5 * x**2 - 4.0 * x + 2.0
            else:
                c = 0.0
            taps.append((min(max(src, 0), in_size - 1), c))
            total += c
        if total != 0.0:
            for k, (src, c) in enumerate(taps):
                idx[i, k] = src
                weight[i, k] = c / total
    return idx, weight


_CACHE: dict[tuple[int, int, int], tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]] = {}


def _tables(in_w: int, in_h: int, size: int):
    key = (in_w, in_h, size)
    if key not in _CACHE:
        wx_idx, wx_w = _taps(size, in_w)
        wy_idx, wy_w = _taps(size, in_h)
        _CACHE[key] = (wx_idx, wx_w, wy_idx, wy_w)
    return _CACHE[key]


def resize_cubic(gray: np.ndarray, size: int = SIZE) -> np.ndarray:
    """Resize a 2-D uint8 array to size x size, matching the C++ order."""
    h, w = gray.shape
    wx_idx, wx_w, wy_idx, wy_w = _tables(w, h, size)
    src = gray.astype(np.float64)

    # Horizontal pass: h x size.
    tmp = np.zeros((h, size), dtype=np.float64)
    for k in range(4):
        term = src[:, wx_idx[:, k]] * wx_w[:, k]
        tmp = term if k == 0 else tmp + term

    # Vertical pass: size x size.
    out = np.zeros((size, size), dtype=np.float64)
    for k in range(4):
        term = tmp[wy_idx[:, k], :] * wy_w[:, k][:, None]
        out = term if k == 0 else out + term
    return out


def preprocess(gray: np.ndarray, size: int = SIZE) -> np.ndarray:
    """uint8 grayscale (0 = ink) -> float32 [1, 3, size, size] in [-1, 1]."""
    resized = resize_cubic(gray, size)
    scaled = (resized / 255.0 - 0.5) / 0.5
    rgb = np.repeat(scaled[:, :, None], 3, axis=2)
    return rgb.transpose(2, 0, 1)[None, ...].astype(np.float32)

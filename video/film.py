"""infinit — 30-second desktop launch film (1920x1080, 60 fps, English).

Source plates are the real desktop captures in docs/store/captures/en-extra/,
produced by app/test/store_screens_test.dart. No UI is mocked or redrawn; the
animation is an editorial camera over those captures plus kinetic type.

Build:  python3 video/make.py
Stills: python3 video/preview.py 0 45 180 ...
"""
from __future__ import annotations

import math
import sys
from pathlib import Path

import numpy as np
import skia as sk
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SCRIPTS = Path.home() / ".agents/skills/cinetic-studio/scripts"
sys.path.insert(0, str(SCRIPTS))

import kinetic as kt  # noqa: E402
import lettering as lt  # noqa: E402
import stage as st  # noqa: E402

W, H, FPS, SECONDS = 1920, 1080, 60, 30.0
TOTAL = int(SECONDS * FPS)

CAP = ROOT / "docs/store/captures/en-extra"
FONT = str(ROOT / "app/assets/fonts/SpaceGrotesk.ttf")
MARK = ROOT / "app/assets/branding/infinit-mark.png"

NAVY = (10, 18, 30)
WHITE = (242, 246, 252)
SOFT = (198, 211, 230)
MUTE = (142, 161, 190)
BLUE = (118, 171, 255)
BLUE_DEEP = (72, 136, 240)
MINT = (78, 216, 168)
GREEN = (48, 208, 152)

# Shot boundaries on the 120 BPM half-second grid.
F_ODE, F_GRAPH, F_MATRIX = 0, 300, 510
F_CURVE, F_NOTEBOOK, F_SETTINGS = 750, 900, 1080
F_BENCH, F_END = 1320, 1560
CUTS = (F_ODE, F_GRAPH, F_MATRIX, F_CURVE, F_NOTEBOOK, F_SETTINGS, F_BENCH, F_END)

WIN = (110.0, 256.0, 1700.0, 758.0)  # x, y, w, h

ASSETS: dict[str, sk.Image] = {}


def _img(path: Path) -> sk.Image:
    im = sk.Image.open(str(path))
    if im is None:
        raise FileNotFoundError(path)
    return im


def _colorized_mark(rgb: tuple[int, int, int]) -> sk.Image:
    a = np.array(Image.open(MARK).convert("RGBA"))
    alpha = a[:, :, 3]
    out = np.zeros((a.shape[0], a.shape[1], 4), dtype=np.uint8)
    out[:, :, 0] = rgb[0]
    out[:, :, 1] = rgb[1]
    out[:, :, 2] = rgb[2]
    out[:, :, 3] = alpha
    return sk.Image.fromarray(out)


def _background() -> sk.Image:
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    bg = np.zeros((H, W, 3), dtype=np.float32)
    bg[:, :, 0], bg[:, :, 1], bg[:, :, 2] = NAVY
    # Soft studio pools behind where the capture window sits.
    r1 = np.sqrt(((xx - 960) / 1080) ** 2 + ((yy - 430) / 620) ** 2)
    g1 = np.exp(-(r1 * 1.55) ** 2)
    bg += g1[:, :, None] * np.array([11, 22, 40], dtype=np.float32)
    r2 = np.sqrt(((xx - 1480) / 620) ** 2 + ((yy - 860) / 420) ** 2)
    g2 = np.exp(-(r2 * 1.8) ** 2)
    bg += g2[:, :, None] * np.array([4, 12, 22], dtype=np.float32)
    # Quiet engineering grid, 1 px lines every 80 px.
    line = np.zeros((H, W), dtype=np.float32)
    line[:, ::80] = 1.0
    line[::80, :] = 1.0
    bg += line[:, :, None] * np.array([12, 22, 38], dtype=np.float32)
    # Vignette.
    v = 1.0 - 0.30 * np.clip((np.sqrt(((xx - 960) / 1180) ** 2 + ((yy - 540) / 720) ** 2) - 0.45) / 0.75, 0, 1)
    bg *= v[:, :, None]
    arr = np.clip(np.rint(bg), 0, 255).astype(np.uint8)
    return sk.Image.fromarray(np.dstack([arr, np.full((H, W), 255, dtype=np.uint8)]))


def _load():
    if ASSETS:
        return
    for key, name in (
        ("result", "desktop-result-dark.png"),
        ("graph", "desktop-graph-dark.png"),
        ("matrix", "desktop-matrix-dark.png"),
        ("curve", "desktop-curve-dark.png"),
        ("surface", "desktop-surface-dark.png"),
        ("settings", "desktop-settings-dark.png"),
        ("notebook", "desktop-notebook-dark.png"),
        ("notebook_results", "desktop-notebook-results-dark.png"),
    ):
        ASSETS[key] = _img(CAP / name)
    ASSETS["bg"] = _background()
    ASSETS["mark_white"] = _colorized_mark((242, 246, 252))
    ASSETS["mark_blue"] = _colorized_mark((122, 176, 255))

    axes_med = {"wght": 500}
    axes_sem = {"wght": 600}
    axes_bold = {"wght": 700}

    def placed(text, size, y, axes=axes_med, tracking=0.0):
        return lt.shape(FONT, text, tracking=tracking, axes=axes).place(
            size, 960, y, align=0.5, center_ink=True
        )

    # Headlines, one place to read: centre x, optical centre y = 146.
    ASSETS["run_ode"] = kt.Phrase(
        placed("Exact answers. Every step.", 80, 146), ["Exact", "answers.", "Every", "step."]
    )
    ASSETS["run_graph"] = kt.Phrase(
        placed("See the whole family.", 80, 146), ["See", "the", "whole", "family."]
    )
    ASSETS["run_matrix"] = kt.Phrase(
        placed("Every row, accounted for.", 80, 146), ["Every", "row,", "accounted", "for."]
    )
    ASSETS["run_3d"] = kt.Phrase(
        placed("Curves and surfaces in 3D.", 80, 146), ["Curves", "and surfaces", "in 3D."]
    )
    ASSETS["run_notebook"] = kt.Phrase(
        placed("A scratchpad for exact math.", 80, 146), ["A scratchpad", "for", "exact", "math."]
    )
    ASSETS["run_off"] = kt.Phrase(
        placed("Offline. No account. No cloud.", 80, 146), ["Offline.", "No account.", "No cloud."]
    )
    ASSETS["run_bench"] = kt.Phrase(
        placed("One exact-math workbench.", 80, 146), ["One", "exact-math", "workbench."]
    )
    ASSETS["lock_word"] = lt.shape(FONT, "infinit", axes=axes_sem).place(
        27, 154, 64, align=0, center_ink=True
    )
    ASSETS["end_word"] = lt.shape(FONT, "infinit", axes=axes_bold).place(
        104, 960, 556, align=0.5, center_ink=True
    )
    end_tag = placed("Exact answers. Every step.", 50, 678, axes=axes_med)
    ASSETS["end_tag"] = end_tag
    ASSETS["end_tag_accent"] = end_tag.select("Every step.")
    ASSETS["end_plat"] = placed(
        "Linux  ·  Windows  ·  Android", 30, 784, axes=axes_med, tracking=0.015
    )


_load()


# ---------------------------------------------------------------- math helpers
def smooth(t, a, b):
    if b <= a:
        return 1.0 if t >= b else 0.0
    x = min(1.0, max(0.0, (t - a) / (b - a)))
    return x * x * (3 - 2 * x)


def smoother(t, a, b):
    if b <= a:
        return 1.0 if t >= b else 0.0
    x = min(1.0, max(0.0, (t - a) / (b - a)))
    return x * x * x * (x * (x * 6 - 15) + 10)


def key(t, keys):
    """Smoothstep interpolation through (time, value) keys."""
    if t <= keys[0][0]:
        return keys[0][1]
    for (t0, v0), (t1, v1) in zip(keys, keys[1:]):
        if t <= t1:
            return v0 + (v1 - v0) * smooth(t, t0, t1)
    return keys[-1][1]


def ease_out(t, a, b):
    p = min(1.0, max(0.0, (t - a) / (b - a)))
    return 1 - (1 - p) ** 3


def clamp01(x):
    return min(1.0, max(0.0, x))


def argb(rgb, a=1.0):
    return sk.Color(int(rgb[0]), int(rgb[1]), int(rgb[2]), int(round(clamp01(a) * 255)))


# ------------------------------------------------------------- drawing helpers
def draw_capture(c, key_name, view, radius=22.0, alpha=1.0, slide=0.0, border=True):
    """Draw a real capture through a rounded window. view = (cx, cy, vw) in capture px."""
    img = ASSETS[key_name]
    x, y, w, h = WIN
    y += slide
    vw = view[2]
    vh = vw * (h / w)
    scale = w / vw
    dst_x = x + (-(view[0] - vw / 2)) * scale
    dst_y = y + (-(view[1] - vh / 2)) * scale
    dst_w, dst_h = 1920 * scale, 1290 * scale
    rect = sk.Rect.MakeXYWH(x, y, w, h)
    rr = sk.RRect.MakeRectXY(rect, radius, radius)
    if alpha < 0.999:
        c.saveLayerAlpha(None, int(round(alpha * 255)))
    # Shadow.
    shadow = sk.Paint(AntiAlias=True, Color=argb((0, 0, 0), 0.55 * alpha))
    shadow.setMaskFilter(sk.MaskFilter.MakeBlur(sk.kNormal_BlurStyle, 34))
    c.drawRRect(sk.RRect.MakeRectXY(sk.Rect.MakeXYWH(x - 10, y + 20, w + 20, h + 14), 34, 34), shadow)
    c.save()
    c.clipRRect(rr, True)
    paint = sk.Paint(AntiAlias=True)
    sampling = sk.SamplingOptions(sk.FilterMode.kLinear, sk.MipmapMode.kLinear)
    c.drawImageRect(
        img,
        sk.Rect.MakeXYWH(0, 0, img.width(), img.height()),
        sk.Rect.MakeXYWH(dst_x, dst_y, dst_w, dst_h),
        sampling,
        paint,
    )
    c.restore()
    if border:
        bp = sk.Paint(AntiAlias=True, Color=argb((128, 168, 236), 0.24 * alpha))
        bp.setStyle(sk.Paint.kStroke_Style)
        bp.setStrokeWidth(1.4)
        c.drawRRect(sk.RRect.MakeRectXY(sk.Rect.MakeXYWH(x + 0.5, y + 0.5, w - 1, h - 1), radius, radius), bp)
        hp = sk.Paint(AntiAlias=True, Color=argb((190, 214, 255), 0.16 * alpha))
        hp.setStyle(sk.Paint.kStroke_Style)
        hp.setStrokeWidth(1.0)
        c.drawLine(x + radius + 6, y + 1.2, x + w - radius - 6, y + 1.2, hp)
    if alpha < 0.999:
        c.restore()


def map_pt(px, py, view, slide=0.0):
    x, y, w, h = WIN
    y += slide
    vw = view[2]
    vh = vw * (h / w)
    scale = w / vw
    return x + (px - (view[0] - vw / 2)) * scale, y + (py - (view[1] - vh / 2)) * scale


def draw_bracket(c, rect_cap, view, color=(118, 171, 255), alpha=1.0, progress=1.0,
                 corner=20.0, slide=0.0, fill=None):
    """Four focus corners in capture space, mapped through the current camera."""
    if alpha <= 0.01 or progress <= 0:
        return
    x0, y0 = map_pt(rect_cap[0], rect_cap[1], view, slide)
    x1, y1 = map_pt(rect_cap[2], rect_cap[3], view, slide)
    pad = (1 - progress) * 14.0
    x0 -= pad; y0 -= pad; x1 += pad; y1 += pad
    if fill is not None:
        fp = sk.Paint(AntiAlias=True, Color=argb(color, fill * alpha))
        c.drawRoundRect(sk.Rect.MakeLTRB(x0, y0, x1, y1), 10, 10, fp)
    k = min(corner, abs(x1 - x0) * 0.3, abs(y1 - y0) * 0.35)
    path = sk.Path()
    path.moveTo(x0, y0 + k); path.lineTo(x0, y0); path.lineTo(x0 + k, y0)
    path.moveTo(x1 - k, y0); path.lineTo(x1, y0); path.lineTo(x1, y0 + k)
    path.moveTo(x1, y1 - k); path.lineTo(x1, y1); path.lineTo(x1 - k, y1)
    path.moveTo(x0 + k, y1); path.lineTo(x0, y1); path.lineTo(x0, y1 - k)
    glow = sk.Paint(AntiAlias=True, Color=argb(color, 0.42 * alpha))
    glow.setStyle(sk.Paint.kStroke_Style); glow.setStrokeWidth(7.0)
    glow.setStrokeCap(sk.Paint.kRound_Cap); glow.setStrokeJoin(sk.Paint.kRound_Join)
    glow.setMaskFilter(sk.MaskFilter.MakeBlur(sk.kNormal_BlurStyle, 7))
    c.drawPath(path, glow)
    line = sk.Paint(AntiAlias=True, Color=argb(color, alpha))
    line.setStyle(sk.Paint.kStroke_Style); line.setStrokeWidth(2.6)
    line.setStrokeCap(sk.Paint.kRound_Cap); line.setStrokeJoin(sk.Paint.kRound_Join)
    c.drawPath(path, line)


def draw_headline(c, phrase, t, onsets, colors, half=0.105, offset=(0.0, 15.0), lead=0.03):
    readings = phrase.read(t, onsets, half=half, offset=offset, balance=True, lead=lead)
    for r_i, reading in enumerate(readings):
        col = colors[r_i] if r_i < len(colors) else colors[-1]
        reading.draw(c, argb(col), start_color=argb(col, 0.0), blur=3.2)


def draw_lockup(c, alpha=1.0):
    if alpha <= 0.01:
        return
    img = ASSETS["mark_white"]
    paint = sk.Paint(AntiAlias=True)
    paint.setColorFilter(sk.ColorFilters.Blend(argb((240, 245, 253), 0.88 * alpha), sk.BlendMode.kSrcIn))
    mw, mh = 35.0, 17.5
    c.drawImageRect(
        img,
        sk.Rect.MakeXYWH(0, 0, img.width(), img.height()),
        sk.Rect.MakeXYWH(110, 64 - mh / 2, mw, mh),
        sk.SamplingOptions(sk.FilterMode.kLinear, sk.MipmapMode.kLinear),
        paint,
    )
    wp = sk.Paint(AntiAlias=True, Color=argb((238, 244, 253), 0.9 * alpha))
    c.drawPath(ASSETS["lock_word"].path, wp)


def draw_brand_mark(c, cx, cy, width, alpha=1.0, scale=1.0, sheen=None):
    img = ASSETS["mark_white"]
    h = width * 0.5
    w = width * scale
    hh = h * scale
    rect = sk.Rect.MakeXYWH(cx - w / 2, cy - hh / 2, w, hh)
    sampling = sk.SamplingOptions(sk.FilterMode.kLinear, sk.MipmapMode.kLinear)
    white = sk.Paint(AntiAlias=True)
    white.setColorFilter(sk.ColorFilters.Blend(argb(WHITE, alpha), sk.BlendMode.kSrcIn))
    c.drawImageRect(img, sk.Rect.MakeXYWH(0, 0, img.width(), img.height()), rect, sampling, white)
    if sheen is not None:
        # Soft diagonal blue sweep clipped to the mark's alpha.
        blue = sk.Paint(AntiAlias=True)
        blue.setColorFilter(sk.ColorFilters.Blend(argb((120, 174, 255), 0.95 * alpha), sk.BlendMode.kSrcIn))
        c.save()
        c.clipRect(rect)
        band = sk.Path()
        bx = rect.left() - 80 + sheen * (rect.width() + 160)
        band.moveTo(bx - 46, rect.top() - 10); band.lineTo(bx + 42, rect.top() - 10)
        band.lineTo(bx - 18, rect.bottom() + 10); band.lineTo(bx - 106, rect.bottom() + 10)
        band.close()
        c.clipPath(band, True)
        c.drawImageRect(img, sk.Rect.MakeXYWH(0, 0, img.width(), img.height()), rect, sampling, blue)
        c.restore()


def draw_brand_plate(c, color=BLUE, alpha=0.12, cx=960, cy=460, radius=620):
    shader = sk.GradientShader.MakeRadial(
        center=(cx, cy), radius=radius,
        colors=[argb(color, alpha), argb(color, 0.0)],
    )
    p = sk.Paint(AntiAlias=True, Shader=shader)
    c.drawRect(sk.Rect.MakeWH(W, H), p)


# ---------------------------------------------------------------------- scenes
def scene_ode(c, t, frame):
    view = (
        key(t, [(0.0, 644.0), (0.55, 646.0), (3.35, 962.0), (5.0, 958.0)]),
        key(t, [(0.0, 314.0), (0.55, 308.0), (3.35, 892.0), (5.0, 914.0)]),
        key(t, [(0.0, 985.0), (0.55, 960.0), (3.35, 1630.0), (5.0, 1560.0)]),
    )
    draw_capture(c, "result", view)
    # Focus bracket on the exact answer, echoing the app's own blue caret.
    a = smooth(t, 0.08, 0.26) * (1 - smooth(t, 1.74, 2.00))
    p = ease_out(t, 0.08, 0.40)
    draw_bracket(c, (178, 242, 500, 358), view, color=(104, 164, 255), alpha=a, progress=p, corner=20)
    # Verified accent glow at the badge.
    gv = smooth(t, 0.10, 0.40) * (1 - smooth(t, 1.2, 1.8))
    if gv > 0.01:
        sx, sy = map_pt(261, 155, view)
        shader = sk.GradientShader.MakeRadial(
            center=(sx, sy), radius=78,
            colors=[argb(GREEN, 0.13 * gv), argb(GREEN, 0.0)],
        )
        c.drawCircle(sx, sy, 78, sk.Paint(AntiAlias=True, Shader=shader,
                     BlendMode=sk.BlendMode.kPlus))
    draw_headline(c, ASSETS["run_ode"], t,
                  [0.02, 0.14, 1.50, 1.62],
                  [WHITE, WHITE, BLUE, BLUE])


def scene_graph(c, t, frame):
    view = (
        key(t, [(5.0, 960.0), (8.5, 963.0)]),
        key(t, [(5.0, 768.0), (8.5, 772.0)]),
        key(t, [(5.0, 1600.0), (8.5, 1510.0)]),
    )
    draw_capture(c, "graph", view)
    a = smooth(t, 5.06, 5.24) * (1 - smooth(t, 8.32, 8.48))
    p = ease_out(t, 5.06, 5.42)
    draw_bracket(c, (262, 602, 1658, 872), view, color=(104, 164, 255), alpha=a, progress=p, corner=24)
    # Slowly sweeping blue light on the direction field.
    s = smooth(t, 5.15, 8.4)
    cx, cy = map_pt(420 + 1100 * s, 730, view)
    shader = sk.GradientShader.MakeRadial(
        center=(cx, cy), radius=260,
        colors=[argb((100, 160, 255), 0.10), argb((100, 160, 255), 0.0)],
    )
    c.drawCircle(cx, cy, 260, sk.Paint(AntiAlias=True, Shader=shader, BlendMode=sk.BlendMode.kPlus))
    draw_headline(c, ASSETS["run_graph"], t,
                  [5.06, 5.17, 5.36, 5.50],
                  [WHITE, WHITE, WHITE, BLUE])


MATRIX_ANSWER = (178, 242, 500, 358)
STEP_RECTS = (
    (204, 616, 1580, 864),
    (204, 891, 1580, 956),
    (204, 984, 1580, 1049),
    (204, 1141, 1580, 1272),
)
STEP_TIMES = (10.0, 10.5, 11.0, 11.5)  # frames 600, 630, 660, 690
MATRIX_CAM = [
    (8.50, 884.0, 330.0, 1480.0),
    (9.42, 884.0, 336.0, 1480.0),
    (9.94, 879.0, 946.0, 1560.0),
    (12.50, 880.0, 950.0, 1540.0),
]


def _cam_keys(keys, t):
    return tuple(key(t, [(k[0], k[i]) for k in keys]) for i in (1, 2, 3))


def scene_matrix(c, t, frame):
    view = _cam_keys(MATRIX_CAM, t)
    draw_capture(c, "matrix", view)
    # Answer bracket first.
    a0 = smooth(t, 8.6, 8.78) * (1 - smooth(t, 9.45, 9.66))
    draw_bracket(c, MATRIX_ANSWER, view, color=(104, 164, 255), alpha=a0,
                 progress=ease_out(t, 8.6, 8.94), corner=20)
    # Step bracket follows the walk through steps 1..4.
    if t >= STEP_TIMES[0] - 0.04:
        idx = 0
        for j, ts in enumerate(STEP_TIMES):
            if t >= ts - 0.04:
                idx = j
        rect = list(STEP_RECTS[idx])
        if idx > 0:
            prev = list(STEP_RECTS[idx - 1])
            p = smooth(t, STEP_TIMES[idx] - 0.04, STEP_TIMES[idx] + 0.10)
            rect = [prev[i] + (rect[i] - prev[i]) * p for i in range(4)]
        p = ease_out(t, STEP_TIMES[0] - 0.04, STEP_TIMES[0] + 0.16)
        col = GREEN if idx == 3 else (104, 164, 255)
        # Soft flash on the landing.
        since = t - STEP_TIMES[idx]
        flash = max(0.0, 1 - since / 0.28) if since >= 0 else 0.0
        draw_bracket(c, rect, view, color=col, alpha=smooth(t, 9.93, 10.02), progress=p,
                     corner=18, fill=0.05 + 0.10 * flash)
        if idx == 3 and flash > 0:
            draw_bracket(c, rect, view, color=GREEN, alpha=0.65 * flash, progress=1.0,
                         corner=18, fill=0.0)
    draw_headline(c, ASSETS["run_matrix"], t,
                  [8.56, 8.68, 8.88, 9.06],
                  [WHITE, WHITE, BLUE, BLUE])


def scene_curve(c, t, frame):
    view = (
        key(t, [(12.5, 960.0), (15.0, 962.0)]),
        key(t, [(12.5, 858.0), (15.0, 860.0)]),
        key(t, [(12.5, 1340.0), (15.0, 1220.0)]),
    )
    draw_capture(c, "curve", view)
    sx, sy = map_pt(962, 862, view)
    shader = sk.GradientShader.MakeRadial(
        center=(sx, sy), radius=250,
        colors=[argb((95, 150, 255), 0.12 * smooth(t, 12.5, 13.1)), argb((95, 150, 255), 0.0)],
    )
    c.drawCircle(sx, sy, 250, sk.Paint(AntiAlias=True, Shader=shader, BlendMode=sk.BlendMode.kPlus))
    a = smooth(t, 12.62, 12.82) * (1 - smooth(t, 14.86, 14.99))
    draw_bracket(c, (800, 692, 1138, 1076), view, color=(112, 170, 255), alpha=a,
                 progress=ease_out(t, 12.62, 13.0), corner=22)
    draw_headline(c, ASSETS["run_3d"], t,
                  [12.56, 12.76, 13.00],
                  [WHITE, WHITE, BLUE])


def scene_notebook(c, t, frame):
    # Top of the notebook: title, markdown and the derivative cell.
    view1 = (
        key(t, [(15.0, 960.0), (16.36, 964.0)]),
        key(t, [(15.0, 496.0), (16.36, 602.0)]),
        key(t, [(15.0, 1760.0), (16.36, 1690.0)]),
    )
    if t < 16.27:
        draw_capture(c, "notebook", view1)
        a1 = smooth(t, 15.16, 15.34) * (1 - smooth(t, 16.02, 16.18))
        draw_bracket(c, (164, 660, 640, 856), view1, color=(112, 170, 255), alpha=a1,
                     progress=ease_out(t, 15.16, 15.54), corner=18)
    # Scrolled down: the integral and limit cells with their exact outputs.
    fade = smooth(t, 16.20, 16.27)
    if fade > 0:
        view2 = (
            key(t, [(16.20, 960.0), (18.0, 954.0)]),
            key(t, [(16.20, 566.0), (18.0, 620.0)]),
            key(t, [(16.20, 1750.0), (18.0, 1670.0)]),
        )
        draw_capture(c, "notebook_results", view2, alpha=fade)
        a2 = smooth(t, 16.42, 16.60) * (1 - smooth(t, 17.80, 17.98))
        draw_bracket(c, (164, 680, 350, 852), view2, color=(112, 170, 255), alpha=a2,
                     progress=ease_out(t, 16.42, 16.82), corner=16)
        sx, sy = map_pt(220, 770, view2)
        gv = smooth(t, 16.46, 16.78) * (1 - smooth(t, 17.2, 17.7))
        if gv > 0.01:
            shader = sk.GradientShader.MakeRadial(
                center=(sx, sy), radius=96,
                colors=[argb(GREEN, 0.14 * gv), argb(GREEN, 0.0)],
            )
            c.drawCircle(sx, sy, 96, sk.Paint(AntiAlias=True, Shader=shader,
                         BlendMode=sk.BlendMode.kPlus))
    draw_headline(c, ASSETS["run_notebook"], t,
                  [15.04, 15.16, 15.32, 15.46],
                  [WHITE, WHITE, BLUE, BLUE])


SWATCHES = [
    ((614, 855), (93, 218, 233)),
    ((1005, 855), (111, 141, 248)),
    ((1395, 855), (48, 212, 174)),
    ((614, 943), (251, 170, 47)),
    ((1003, 941), (245, 141, 190)),
    ((1398, 943), (147, 196, 227)),
]
SWATCH_TIMES = (18.50, 18.75, 19.0, 19.25, 19.5, 19.75)


def scene_settings(c, t, frame):
    view = (
        key(t, [(18.0, 960.0), (20.25, 956.0), (22.0, 956.0)]),
        key(t, [(18.0, 508.0), (18.95, 514.0), (20.25, 762.0), (22.0, 778.0)]),
        key(t, [(18.0, 1680.0), (18.95, 1672.0), (20.25, 1500.0), (22.0, 1456.0)]),
    )
    draw_capture(c, "settings", view)
    # Local-storage promise bracket.
    a = smooth(t, 18.10, 18.34) * (1 - smooth(t, 19.18, 19.48))
    draw_bracket(c, (246, 184, 922, 240), view, color=GREEN, alpha=a,
                 progress=ease_out(t, 18.10, 18.46), corner=14, fill=0.045)
    # Accent palette swatch rings on the arpeggio.
    for i, ((cx, cy), col) in enumerate(SWATCHES):
        ts = SWATCH_TIMES[i]
        if ts <= t < ts + 0.5:
            u = (t - ts) / 0.5
            sx, sy = map_pt(cx, cy, view)
            r_now = (17 + 22 * ease_out(u, 0, 1)) * (WIN[2] / view[2])
            ring = sk.Paint(AntiAlias=True, Color=argb(col, 0.85 * (1 - u) ** 1.4))
            ring.setStyle(sk.Paint.kStroke_Style)
            ring.setStrokeWidth(3.0 * (1 - 0.5 * u))
            c.drawCircle(sx, sy, r_now, ring)
            glow = sk.GradientShader.MakeRadial(center=(sx, sy), radius=r_now + 16,
                                                colors=[argb(col, 0.22 * (1 - u)), argb(col, 0.0)])
            c.drawCircle(sx, sy, r_now + 16, sk.Paint(AntiAlias=True, Shader=glow, BlendMode=sk.BlendMode.kPlus))
    draw_headline(c, ASSETS["run_off"], t,
                  [18.06, 18.48, 18.90],
                  [MINT, WHITE, WHITE])


BENCH = (
    # key, x, y, w, h, view cx, cy keys, vw keys
    ("result", 110.0, 286.0, 544.0, 700.0, 566.0, (600.0, 690.0), (880.0, 880.0)),
    ("matrix", 688.0, 256.0, 544.0, 700.0, 545.0, (600.0, 705.0), (880.0, 880.0)),
    ("surface", 1266.0, 272.0, 544.0, 700.0, 954.0, (852.0, 864.0), (580.0, 542.0)),
)


def scene_bench(c, t, frame):
    t_local = t - 22.0
    for i, (key_name, x, y, w, h, cx, cy_keys, vw_keys) in enumerate(BENCH):
        p = ease_out(t, 22.0 + i * 0.03, 22.34 + i * 0.03)
        slide = 6.0 + (1 - p) * 18.0
        alpha = 1.0
        s_b = smooth(t, 22.1, 26.0)
        view = (cx, cy_keys[0] + (cy_keys[1] - cy_keys[0]) * s_b,
                vw_keys[0] + (vw_keys[1] - vw_keys[0]) * s_b)
        _draw_panel(c, key_name, (x, y + slide, w, h), view, alpha)
    # One thin accent rule that ties the three panels, drawn on the cut.
    p = ease_out(t, 22.12, 22.55)
    if p > 0:
        y_rule = 1040.0
        line = sk.Paint(AntiAlias=True, Color=argb((104, 164, 255), 0.35 * p))
        line.setStrokeWidth(1.5)
        half = 850 * p
        c.drawLine(960 - half, y_rule, 960 + half, y_rule, line)
        dot = sk.Paint(AntiAlias=True, Color=argb(MINT, 0.9 * p))
        c.drawCircle(960, y_rule, 3.6, dot)
    draw_headline(c, ASSETS["run_bench"], t,
                  [22.04, 22.28, 22.54],
                  [WHITE, WHITE, BLUE])


def _draw_panel(c, key_name, rect, view, alpha=1.0):
    img = ASSETS[key_name]
    x, y, w, h = rect
    vw = view[2]
    vh = vw * (h / w)
    scale = w / vw
    dst_x = x + (-(view[0] - vw / 2)) * scale
    dst_y = y + (-(view[1] - vh / 2)) * scale
    rr = sk.RRect.MakeRectXY(sk.Rect.MakeXYWH(x, y, w, h), 20, 20)
    if alpha < 0.999:
        c.saveLayerAlpha(None, int(round(alpha * 255)))
    shadow = sk.Paint(AntiAlias=True, Color=argb((0, 0, 0), 0.5 * alpha))
    shadow.setMaskFilter(sk.MaskFilter.MakeBlur(sk.kNormal_BlurStyle, 26))
    c.drawRRect(sk.RRect.MakeRectXY(sk.Rect.MakeXYWH(x - 8, y + 16, w + 16, h + 10), 28, 28), shadow)
    c.save()
    c.clipRRect(rr, True)
    c.drawImageRect(
        img,
        sk.Rect.MakeXYWH(0, 0, img.width(), img.height()),
        sk.Rect.MakeXYWH(dst_x, dst_y, img.width() * scale, img.height() * scale),
        sk.SamplingOptions(sk.FilterMode.kLinear, sk.MipmapMode.kLinear),
        sk.Paint(AntiAlias=True),
    )
    # Feather cropped UI edges into the panel's navy so nothing ends mid-word.
    navy = argb(NAVY, 0.98)
    clear = argb(NAVY, 0.0)
    if key_name != "surface":
        for xa, xb, ca, cb in ((x, x + 86, navy, clear), (x + w, x + w - 86, navy, clear)):
            sh = sk.GradientShader.MakeLinear([(xa, 0), (xb, 0)], [ca, cb])
            c.drawRect(sk.Rect.MakeXYWH(min(xa, xb), y, 86, h), sk.Paint(Shader=sh))
        for ya, yb, ca, cb in ((y, y + 44, navy, clear), (y + h, y + h - 54, navy, clear)):
            sh = sk.GradientShader.MakeLinear([(0, ya), (0, yb)], [ca, cb])
            c.drawRect(sk.Rect.MakeXYWH(x, min(ya, yb), w, abs(yb - ya)), sk.Paint(Shader=sh))
    c.restore()
    bp = sk.Paint(AntiAlias=True, Color=argb((128, 168, 236), 0.26 * alpha))
    bp.setStyle(sk.Paint.kStroke_Style)
    bp.setStrokeWidth(1.4)
    c.drawRRect(sk.RRect.MakeRectXY(sk.Rect.MakeXYWH(x + 0.5, y + 0.5, w - 1, h - 1), 20, 20), bp)
    # Accent corner tabs on the top edge.
    tab = sk.Paint(AntiAlias=True, Color=argb((118, 171, 255), 0.9 * alpha))
    c.drawRoundRect(sk.Rect.MakeXYWH(x + 22, y + 18, 34, 3), 1.5, 1.5, tab)
    if alpha < 0.999:
        c.restore()


def scene_end(c, t, frame):
    # Background pool widens as the card settles.
    draw_brand_plate(c, color=(70, 128, 236), alpha=0.12 + 0.03 * smooth(t, 26.0, 27.0),
                     cx=960, cy=500, radius=640)
    # Mark.
    p = ease_out(t, 26.0, 26.40)
    alpha = 0.62 + 0.38 * smooth(t, 26.0, 26.22)
    draw_brand_mark(c, 960, 400 + (1 - p) * 14, 300.0, alpha=alpha, scale=0.90 + 0.10 * p,
                    sheen=smooth(t, 26.16, 26.86) if t < 26.9 else None)
    # Brand name.
    a_w = smooth(t, 26.18, 26.40)
    if a_w > 0:
        dy = (1 - ease_out(t, 26.18, 26.50)) * 10
        wp = sk.Paint(AntiAlias=True, Color=argb(WHITE, a_w))
        c.save()
        c.translate(0, dy)
        c.drawPath(ASSETS["end_word"].path, wp)
        c.restore()
    # Tagline.
    if t >= 26.78:
        u = ease_out(t, 26.78, 27.12)
        dy = (1 - u) * 12
        a_t = smooth(t, 26.78, 27.02)
        c.save()
        c.translate(0, dy)
        c.drawPath(ASSETS["end_tag"].path, sk.Paint(AntiAlias=True, Color=argb(SOFT, a_t)))
        c.drawPath(ASSETS["end_tag_accent"].path, sk.Paint(AntiAlias=True, Color=argb(BLUE, a_t)))
        c.restore()
    # Platforms.
    if t >= 27.42:
        u = ease_out(t, 27.42, 27.74)
        dy = (1 - u) * 8
        a_p = smooth(t, 27.42, 27.66)
        line = sk.Paint(AntiAlias=True, Color=argb((104, 164, 255), 0.32 * a_p))
        line.setStrokeWidth(1.2)
        half = 34 * u
        c.drawLine(960 - half, 741, 960 + half, 741, line)
        c.save()
        c.translate(0, dy)
        c.drawPath(ASSETS["end_plat"].path, sk.Paint(AntiAlias=True, Color=argb(MUTE, a_p)))
        c.restore()
    # Everything is stationary after frame 27.95 (1677).


def scene(t, frame):
    c_surf = sk.Surface(W, H)
    c = c_surf.getCanvas()
    c.clear(argb(NAVY))
    c.drawImage(ASSETS["bg"], 0, 0)
    if t < 5.0:
        scene_ode(c, t, frame)
    elif t < 8.5:
        scene_graph(c, t, frame)
    elif t < 12.5:
        scene_matrix(c, t, frame)
    elif t < 15.0:
        scene_curve(c, t, frame)
    elif t < 18.0:
        scene_notebook(c, t, frame)
    elif t < 22.0:
        scene_settings(c, t, frame)
    elif t < 26.0:
        scene_bench(c, t, frame)
    else:
        scene_end(c, t, frame)
    if t < 26.0:
        # Corner brand lockup sits on every product shot, then hands over to the end card.
        draw_lockup(c, 1.0)
    arr = c_surf.makeImageSnapshot().toarray(colorType=sk.ColorType.kRGB_888x_ColorType)
    return np.ascontiguousarray(arr[:, :, :3])

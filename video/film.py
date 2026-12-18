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

_HERE = Path(__file__).resolve().parent
ROOT = (
    _HERE.parent
    if (_HERE.parent / "docs/store/captures/en-extra").is_dir()
    else Path("/home/RooTx/Desktop/infinit")
)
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
F_NOTE, F_NOTE_PLOT, F_NOTE_RESULTS = 0, 90, 180
F_ODE, F_GRAPH, F_MATRIX = 300, 600, 810
F_GEO, F_GEO_2, F_GEO_3 = 1050, 1140, 1230
F_STATS, F_END = 1320, 1560
CUTS = (
    F_NOTE, F_NOTE_PLOT, F_NOTE_RESULTS,
    F_ODE, F_GRAPH, F_MATRIX,
    F_GEO, F_GEO_2, F_GEO_3,
    F_STATS, F_END,
)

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
        ("curve_bow", "desktop-curve-bow-dark.png"),
        ("surface_curvature", "desktop-surface-curvature-dark.png"),
        ("implicit_saddle", "desktop-implicit-saddle-dark.png"),
        ("notebook_steps", "desktop-notebook-steps-top-dark.png"),
        ("notebook_plot", "desktop-notebook-plot-dark.png"),
        ("notebook_results", "desktop-notebook-results-a-dark.png"),
        ("prob_normal_graph", "desktop-prob-normal-graph-dark.png"),
        ("prob_normal_result", "desktop-prob-normal-result-dark.png"),
        ("stats_describe", "desktop-stats-describe-dark.png"),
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
        placed("Differential equations. Every step.", 80, 146),
        ["Differential", "equations.", "Every", "step."],
    )
    ASSETS["run_graph"] = kt.Phrase(
        placed("See the whole family.", 80, 146), ["See", "the", "whole", "family."]
    )
    ASSETS["run_matrix"] = kt.Phrase(
        placed("Linear algebra, step by step.", 80, 146),
        ["Linear", "algebra,", "step", "by", "step."],
    )
    ASSETS["run_geo"] = kt.Phrase(
        placed("Geometry, in three dimensions.", 80, 146),
        ["Geometry,", "in", "three", "dimensions."],
    )
    ASSETS["run_notebook"] = kt.Phrase(
        placed("Exact math, step by step.", 80, 146),
        ["Exact", "math,", "step", "by", "step."],
    )
    ASSETS["run_stats"] = kt.Phrase(
        placed("Probability. Statistics. Every step.", 80, 146),
        ["Probability.", "Statistics.", "Every", "step."],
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
def scene_notebook(c, t, frame):
    u = t
    if u < 1.5:
        # Derivative cell with the expanded exact step.
        view = (
            key(u, [(0.0, 960.0), (1.5, 954.0)]),
            key(u, [(0.0, 846.0), (1.5, 858.0)]),
            key(u, [(0.0, 1630.0), (1.5, 1540.0)]),
        )
        draw_capture(c, "notebook_steps", view)
        a_out = smooth(u, 0.12, 0.30) * (1 - smooth(u, 0.54, 0.74))
        draw_bracket(c, (158, 695, 650, 880), view, color=(112, 170, 255), alpha=a_out,
                     progress=ease_out(u, 0.12, 0.46), corner=16)
        sx, sy = map_pt(330, 820, view)
        gv = smooth(u, 0.14, 0.38) * (1 - smooth(u, 0.52, 0.72))
        if gv > 0.01:
            shader = sk.GradientShader.MakeRadial(
                center=(sx, sy), radius=120,
                colors=[argb(GREEN, 0.13 * gv), argb(GREEN, 0.0)],
            )
            c.drawCircle(sx, sy, 120, sk.Paint(AntiAlias=True, Shader=shader,
                         BlendMode=sk.BlendMode.kPlus))
        a_step = smooth(u, 0.62, 0.78) * (1 - smooth(u, 1.28, 1.46))
        flash = max(0.0, 1 - (u - 0.62) / 0.30) if u >= 0.62 else 0.0
        draw_bracket(c, (158, 920, 1740, 1070), view, color=GREEN, alpha=a_step,
                     progress=ease_out(u, 0.62, 0.96), corner=18,
                     fill=0.045 + 0.08 * flash)
    elif u < 3.0:
        # Exact output with the inline plot expanded.
        view = (
            key(u, [(1.5, 960.0), (3.0, 962.0)]),
            key(u, [(1.5, 768.0), (3.0, 772.0)]),
            key(u, [(1.5, 1780.0), (3.0, 1740.0)]),
        )
        draw_capture(c, "notebook_plot", view)
        gx, gy = map_pt(960, 980, view)
        gv = smooth(u, 1.52, 1.90) * (1 - smooth(u, 2.72, 2.96))
        if gv > 0.01:
            shader = sk.GradientShader.MakeRadial(
                center=(gx, gy), radius=260,
                colors=[argb((100, 160, 255), 0.10 * gv), argb((100, 160, 255), 0.0)],
            )
            c.drawCircle(gx, gy, 260, sk.Paint(AntiAlias=True, Shader=shader,
                         BlendMode=sk.BlendMode.kPlus))
        a_plot = smooth(u, 1.56, 1.74) * (1 - smooth(u, 2.80, 2.98))
        draw_bracket(c, (170, 800, 1750, 1155), view, color=(104, 164, 255), alpha=a_plot,
                     progress=ease_out(u, 1.56, 1.94), corner=22)
    else:
        # Integral and limit exact outputs, each landed in order.
        view = (
            key(u, [(3.0, 960.0), (5.0, 956.0)]),
            key(u, [(3.0, 776.0), (5.0, 772.0)]),
            1910.0,
        )
        draw_capture(c, "notebook_results", view)
        a_int = smooth(u, 3.14, 3.30) * (1 - smooth(u, 3.70, 3.90))
        draw_bracket(c, (150, 480, 335, 650), view, color=(104, 164, 255), alpha=a_int,
                     progress=ease_out(u, 3.14, 3.50), corner=14, fill=0.05)
        gx, gy = map_pt(225, 570, view)
        gv = smooth(u, 3.16, 3.38) * (1 - smooth(u, 3.62, 3.82))
        if gv > 0.01:
            shader = sk.GradientShader.MakeRadial(
                center=(gx, gy), radius=110,
                colors=[argb(GREEN, 0.14 * gv), argb(GREEN, 0.0)],
            )
            c.drawCircle(gx, gy, 110, sk.Paint(AntiAlias=True, Shader=shader,
                         BlendMode=sk.BlendMode.kPlus))
        a_lim = smooth(u, 3.86, 4.02) * (1 - smooth(u, 4.72, 4.96))
        flash = max(0.0, 1 - (u - 3.86) / 0.32) if u >= 3.86 else 0.0
        draw_bracket(c, (150, 1080, 300, 1190), view, color=GREEN, alpha=a_lim,
                     progress=ease_out(u, 3.86, 4.22), corner=14,
                     fill=0.045 + 0.09 * flash)
        gx2, gy2 = map_pt(215, 1155, view)
        gv2 = smooth(u, 3.88, 4.10) * (1 - smooth(u, 4.38, 4.68))
        if gv2 > 0.01:
            shader = sk.GradientShader.MakeRadial(
                center=(gx2, gy2), radius=110,
                colors=[argb(GREEN, 0.14 * gv2), argb(GREEN, 0.0)],
            )
            c.drawCircle(gx2, gy2, 110, sk.Paint(AntiAlias=True, Shader=shader,
                         BlendMode=sk.BlendMode.kPlus))
    draw_headline(c, ASSETS["run_notebook"], u,
                  [0.04, 0.16, 0.38, 0.48, 0.58],
                  [WHITE, WHITE, BLUE, BLUE, BLUE])


def scene_ode(c, t, frame):
    u = t - 5.0
    view = (
        key(u, [(0.0, 644.0), (0.55, 646.0), (3.35, 962.0), (5.0, 958.0)]),
        key(u, [(0.0, 314.0), (0.55, 308.0), (3.35, 892.0), (5.0, 914.0)]),
        key(u, [(0.0, 985.0), (0.55, 960.0), (3.35, 1630.0), (5.0, 1560.0)]),
    )
    draw_capture(c, "result", view)
    # Focus bracket on the exact answer, echoing the app's own blue caret.
    a = smooth(u, 0.08, 0.26) * (1 - smooth(u, 1.74, 2.00))
    p = ease_out(u, 0.08, 0.40)
    draw_bracket(c, (178, 242, 500, 358), view, color=(104, 164, 255), alpha=a, progress=p, corner=20)
    # Verified accent glow at the badge.
    gv = smooth(u, 0.10, 0.40) * (1 - smooth(u, 1.2, 1.8))
    if gv > 0.01:
        sx, sy = map_pt(261, 155, view)
        shader = sk.GradientShader.MakeRadial(
            center=(sx, sy), radius=78,
            colors=[argb(GREEN, 0.13 * gv), argb(GREEN, 0.0)],
        )
        c.drawCircle(sx, sy, 78, sk.Paint(AntiAlias=True, Shader=shader,
                     BlendMode=sk.BlendMode.kPlus))
    # Solution path bracket as the camera settles on the step-by-step proof.
    a_s = smooth(u, 2.12, 2.38) * (1 - smooth(u, 4.76, 4.98))
    draw_bracket(c, (196, 678, 1720, 1160), view, color=(104, 164, 255), alpha=a_s,
                 progress=ease_out(u, 2.12, 2.58), corner=22, fill=0.035)
    draw_headline(c, ASSETS["run_ode"], u,
                  [0.02, 0.14, 1.50, 1.62],
                  [WHITE, WHITE, BLUE, BLUE])


def scene_graph(c, t, frame):
    u = t - 10.0
    view = (
        key(u, [(0.0, 960.0), (3.5, 963.0)]),
        key(u, [(0.0, 768.0), (3.5, 772.0)]),
        key(u, [(0.0, 1600.0), (3.5, 1510.0)]),
    )
    draw_capture(c, "graph", view)
    a = smooth(u, 0.06, 0.24) * (1 - smooth(u, 3.32, 3.48))
    p = ease_out(u, 0.06, 0.42)
    draw_bracket(c, (262, 602, 1658, 872), view, color=(104, 164, 255), alpha=a, progress=p, corner=24)
    # Slowly sweeping blue light on the direction field.
    s = smooth(u, 0.15, 3.4)
    cx, cy = map_pt(420 + 1100 * s, 730, view)
    shader = sk.GradientShader.MakeRadial(
        center=(cx, cy), radius=260,
        colors=[argb((100, 160, 255), 0.10), argb((100, 160, 255), 0.0)],
    )
    c.drawCircle(cx, cy, 260, sk.Paint(AntiAlias=True, Shader=shader, BlendMode=sk.BlendMode.kPlus))
    draw_headline(c, ASSETS["run_graph"], u,
                  [0.06, 0.17, 0.36, 0.50],
                  [WHITE, WHITE, WHITE, BLUE])


MATRIX_ANSWER = (178, 242, 500, 358)
STEP_RECTS = (
    (204, 616, 1580, 864),
    (204, 891, 1580, 956),
    (204, 984, 1580, 1049),
    (204, 1141, 1580, 1272),
)
STEP_TIMES = (1.5, 2.0, 2.5, 3.0)  # frames 900, 930, 960, 990
MATRIX_CAM = [
    (0.0, 884.0, 330.0, 1480.0),
    (0.92, 884.0, 336.0, 1480.0),
    (1.44, 879.0, 946.0, 1560.0),
    (4.0, 880.0, 950.0, 1540.0),
]


def _cam_keys(keys, t):
    return tuple(key(t, [(k[0], k[i]) for k in keys]) for i in (1, 2, 3))


def scene_matrix(c, t, frame):
    u = t - 13.5
    view = _cam_keys(MATRIX_CAM, u)
    draw_capture(c, "matrix", view)
    # Answer bracket first.
    a0 = smooth(u, 0.1, 0.28) * (1 - smooth(u, 0.95, 1.16))
    draw_bracket(c, MATRIX_ANSWER, view, color=(104, 164, 255), alpha=a0,
                 progress=ease_out(u, 0.1, 0.44), corner=20)
    # Step bracket follows the walk through steps 1..4.
    if u >= STEP_TIMES[0] - 0.04:
        idx = 0
        for j, ts in enumerate(STEP_TIMES):
            if u >= ts - 0.04:
                idx = j
        rect = list(STEP_RECTS[idx])
        if idx > 0:
            prev = list(STEP_RECTS[idx - 1])
            p = smooth(u, STEP_TIMES[idx] - 0.04, STEP_TIMES[idx] + 0.10)
            rect = [prev[i] + (rect[i] - prev[i]) * p for i in range(4)]
        p = ease_out(u, STEP_TIMES[0] - 0.04, STEP_TIMES[0] + 0.16)
        col = GREEN if idx == 3 else (104, 164, 255)
        # Soft flash on the landing.
        since = u - STEP_TIMES[idx]
        flash = max(0.0, 1 - since / 0.28) if since >= 0 else 0.0
        draw_bracket(c, rect, view, color=col, alpha=smooth(u, 1.43, 1.52), progress=p,
                     corner=18, fill=0.05 + 0.10 * flash)
        if idx == 3 and flash > 0:
            draw_bracket(c, rect, view, color=GREEN, alpha=0.65 * flash, progress=1.0,
                         corner=18, fill=0.0)
    draw_headline(c, ASSETS["run_matrix"], u,
                  [0.06, 0.18, 0.38, 0.54, 0.68],
                  [WHITE, WHITE, BLUE, BLUE, BLUE])


GEO_SHOTS = (
    # start, end, asset, cx keys, cy keys, vw keys, bracket rect (capture px)
    (
        0.0, 1.5, "curve_bow",
        ((0.0, 960.0), (1.5, 966.0)),
        ((0.0, 860.0), (1.5, 870.0)),
        ((0.0, 1060.0), (1.5, 990.0)),
        (730, 680, 1270, 1075),
    ),
    (
        1.5, 3.0, "surface_curvature",
        ((1.5, 975.0), (3.0, 982.0)),
        ((1.5, 852.0), (3.0, 846.0)),
        ((1.5, 1300.0), (3.0, 1190.0)),
        (760, 655, 1220, 1005),
    ),
    (
        3.0, 4.5, "implicit_saddle",
        ((3.0, 980.0), (4.5, 986.0)),
        ((3.0, 858.0), (4.5, 848.0)),
        ((3.0, 1390.0), (4.5, 1260.0)),
        (750, 585, 1295, 1130),
    ),
)


def scene_geometry(c, t, frame):
    u = t - 17.5
    for start, end, key_name, cx, cy, vw, rect in GEO_SHOTS:
        if start <= u < end:
            view = (key(u, cx), key(u, cy), key(u, vw))
            draw_capture(c, key_name, view)
            gx, gy = map_pt((rect[0] + rect[2]) / 2, (rect[1] + rect[3]) / 2, view)
            gv = smooth(u, start, start + 0.36) * (1 - smooth(u, end - 0.28, end))
            if gv > 0.01:
                shader = sk.GradientShader.MakeRadial(
                    center=(gx, gy), radius=280,
                    colors=[argb((95, 150, 255), 0.11 * gv), argb((95, 150, 255), 0.0)],
                )
                c.drawCircle(gx, gy, 280, sk.Paint(AntiAlias=True, Shader=shader,
                             BlendMode=sk.BlendMode.kPlus))
            draw_bracket(c, rect, view, color=(112, 170, 255),
                         alpha=smooth(u, start + 0.04, start + 0.22),
                         progress=ease_out(u, start + 0.06, start + 0.42), corner=22)
            break
    draw_headline(c, ASSETS["run_geo"], u,
                  [0.06, 0.16, 0.34, 0.48],
                  [WHITE, WHITE, WHITE, BLUE])


STATS_HERO = (110.0, 256.0, 960.0, 758.0)
STATS_TOP = (1090.0, 256.0, 720.0, 367.0)
STATS_BOT = (1090.0, 647.0, 720.0, 367.0)


def map_panel_pt(px, py, rect, view):
    x, y, w, h = rect
    vw = view[2]
    vh = vw * (h / w)
    scale = w / vw
    return x + (px - (view[0] - vw / 2)) * scale, y + (py - (view[1] - vh / 2)) * scale


def draw_panel_bracket(c, rect_panel, view, rect_cap, color=(118, 171, 255), alpha=1.0,
                       progress=1.0, corner=16.0, fill=None):
    if alpha <= 0.01 or progress <= 0:
        return
    x0, y0 = map_panel_pt(rect_cap[0], rect_cap[1], rect_panel, view)
    x1, y1 = map_panel_pt(rect_cap[2], rect_cap[3], rect_panel, view)
    pad = (1 - progress) * 12.0
    x0 -= pad; y0 -= pad; x1 += pad; y1 += pad
    if fill is not None:
        fp = sk.Paint(AntiAlias=True, Color=argb(color, fill * alpha))
        c.drawRoundRect(sk.Rect.MakeLTRB(x0, y0, x1, y1), 8, 8, fp)
    k = min(corner, abs(x1 - x0) * 0.3, abs(y1 - y0) * 0.35)
    path = sk.Path()
    path.moveTo(x0, y0 + k); path.lineTo(x0, y0); path.lineTo(x0 + k, y0)
    path.moveTo(x1 - k, y0); path.lineTo(x1, y0); path.lineTo(x1, y0 + k)
    path.moveTo(x1, y1 - k); path.lineTo(x1, y1); path.lineTo(x1 - k, y1)
    path.moveTo(x0 + k, y1); path.lineTo(x0, y1); path.lineTo(x0, y1 - k)
    glow = sk.Paint(AntiAlias=True, Color=argb(color, 0.42 * alpha))
    glow.setStyle(sk.Paint.kStroke_Style); glow.setStrokeWidth(6.0)
    glow.setStrokeCap(sk.Paint.kRound_Cap); glow.setStrokeJoin(sk.Paint.kRound_Join)
    glow.setMaskFilter(sk.MaskFilter.MakeBlur(sk.kNormal_BlurStyle, 6))
    c.drawPath(path, glow)
    line = sk.Paint(AntiAlias=True, Color=argb(color, alpha))
    line.setStyle(sk.Paint.kStroke_Style); line.setStrokeWidth(2.2)
    line.setStrokeCap(sk.Paint.kRound_Cap); line.setStrokeJoin(sk.Paint.kRound_Join)
    c.drawPath(path, line)


def _draw_panel(c, key_name, rect, view, alpha=1.0, radius=20.0, feather=(0, 0, 0, 0)):
    img = ASSETS[key_name]
    x, y, w, h = rect
    vw = view[2]
    vh = vw * (h / w)
    scale = w / vw
    dst_x = x + (-(view[0] - vw / 2)) * scale
    dst_y = y + (-(view[1] - vh / 2)) * scale
    rr = sk.RRect.MakeRectXY(sk.Rect.MakeXYWH(x, y, w, h), radius, radius)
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
    fl, fr, ft, fb = feather
    if fl or fr or ft or fb:
        navy, clear = argb(NAVY, 0.98), argb(NAVY, 0.0)
        if fl:
            sh = sk.GradientShader.MakeLinear([(x, 0), (x + fl, 0)], [navy, clear])
            c.drawRect(sk.Rect.MakeXYWH(x, y, fl, h), sk.Paint(Shader=sh))
        if fr:
            sh = sk.GradientShader.MakeLinear([(x + w, 0), (x + w - fr, 0)], [navy, clear])
            c.drawRect(sk.Rect.MakeXYWH(x + w - fr, y, fr, h), sk.Paint(Shader=sh))
        if ft:
            sh = sk.GradientShader.MakeLinear([(0, y), (0, y + ft)], [navy, clear])
            c.drawRect(sk.Rect.MakeXYWH(x, y, w, ft), sk.Paint(Shader=sh))
        if fb:
            sh = sk.GradientShader.MakeLinear([(0, y + h), (0, y + h - fb)], [navy, clear])
            c.drawRect(sk.Rect.MakeXYWH(x, y + h - fb, w, fb), sk.Paint(Shader=sh))
    c.restore()
    bp = sk.Paint(AntiAlias=True, Color=argb((128, 168, 236), 0.26 * alpha))
    bp.setStyle(sk.Paint.kStroke_Style)
    bp.setStrokeWidth(1.4)
    c.drawRRect(sk.RRect.MakeRectXY(sk.Rect.MakeXYWH(x + 0.5, y + 0.5, w - 1, h - 1), radius, radius), bp)
    tab = sk.Paint(AntiAlias=True, Color=argb((118, 171, 255), 0.9 * alpha))
    c.drawRoundRect(sk.Rect.MakeXYWH(x + 22, y + 18, 34, 3), 1.5, 1.5, tab)
    if alpha < 0.999:
        c.restore()


def scene_stats(c, t, frame):
    def slide(a, b):
        return (1.0 - ease_out(t, a, b)) * 16.0

    # Left hero panel: normal distribution answer and its density/CDF graph.
    hero = (STATS_HERO[0], STATS_HERO[1] + slide(22.0, 22.36), STATS_HERO[2], STATS_HERO[3])
    vh = (
        key(t, [(22.0, 960.0), (26.0, 968.0)]),
        key(t, [(22.0, 648.0), (26.0, 636.0)]),
        key(t, [(22.0, 1610.0), (26.0, 1560.0)]),
    )
    _draw_panel(c, "prob_normal_graph", hero, vh, feather=(16, 16, 0, 0))
    a_ans = smooth(t, 22.18, 22.36) * (1 - smooth(t, 23.28, 23.58))
    draw_panel_bracket(c, hero, vh, (190, 375, 760, 520), color=(104, 164, 255),
                       alpha=a_ans, progress=ease_out(t, 22.18, 22.54), corner=16,
                       fill=0.045)
    a_graph = smooth(t, 22.86, 23.06) * (1 - smooth(t, 25.50, 25.80))
    draw_panel_bracket(c, hero, vh, (170, 760, 1750, 1165), color=(112, 170, 255),
                       alpha=a_graph, progress=ease_out(t, 22.86, 23.26), corner=22)
    gx, gy = map_panel_pt(960, 980, hero, vh)
    gv = smooth(t, 23.0, 23.4) * (1 - smooth(t, 25.3, 25.7))
    if gv > 0.01:
        shader = sk.GradientShader.MakeRadial(
            center=(gx, gy), radius=190,
            colors=[argb((100, 160, 255), 0.10 * gv), argb((100, 160, 255), 0.0)],
        )
        c.drawCircle(gx, gy, 190, sk.Paint(AntiAlias=True, Shader=shader,
                     BlendMode=sk.BlendMode.kPlus))

    # Top right: the probability solution path, highlighted step by step.
    top = (STATS_TOP[0], STATS_TOP[1] + slide(22.08, 22.44), STATS_TOP[2], STATS_TOP[3])
    vt = (
        key(t, [(22.0, 670.0), (26.0, 675.0)]),
        key(t, [(22.0, 920.0), (26.0, 922.0)]),
        key(t, [(22.0, 1060.0), (26.0, 1035.0)]),
    )
    _draw_panel(c, "prob_normal_result", top, vt, feather=(10, 40, 8, 8))
    a_s1 = smooth(t, 22.46, 22.62) * (1 - smooth(t, 23.28, 23.46))
    draw_panel_bracket(c, top, vt, (205, 705, 1120, 990), color=(104, 164, 255),
                       alpha=a_s1, progress=ease_out(t, 22.46, 22.80), corner=14,
                       fill=0.04)
    a_s2 = smooth(t, 23.42, 23.58) * (1 - smooth(t, 25.55, 25.80))
    flash = max(0.0, 1 - (t - 23.42) / 0.32) if t >= 23.42 else 0.0
    draw_panel_bracket(c, top, vt, (205, 1050, 1120, 1175), color=GREEN,
                       alpha=a_s2, progress=ease_out(t, 23.42, 23.76), corner=14,
                       fill=0.035 + 0.08 * flash)
    chx, chy = map_panel_pt(227, 1148, top, vt)
    chv = smooth(t, 23.44, 23.66) * (1 - smooth(t, 24.0, 24.5))
    if chv > 0.01:
        shader = sk.GradientShader.MakeRadial(
            center=(chx, chy), radius=52,
            colors=[argb(GREEN, 0.17 * chv), argb(GREEN, 0.0)],
        )
        c.drawCircle(chx, chy, 52, sk.Paint(AntiAlias=True, Shader=shader,
                     BlendMode=sk.BlendMode.kPlus))

    # Bottom right: descriptive statistics with exact summary values.
    bot = (STATS_BOT[0], STATS_BOT[1] + slide(22.16, 22.52), STATS_BOT[2], STATS_BOT[3])
    vb = (
        key(t, [(22.0, 665.0), (26.0, 675.0)]),
        key(t, [(22.0, 288.0), (26.0, 285.0)]),
        1000.0,
    )
    _draw_panel(c, "stats_describe", bot, vb, feather=(10, 40, 0, 12))
    a_b = smooth(t, 22.36, 22.54) * (1 - smooth(t, 25.45, 25.72))
    draw_panel_bracket(c, bot, vb, (190, 205, 930, 350), color=(104, 164, 255),
                       alpha=a_b, progress=ease_out(t, 22.36, 22.72), corner=14,
                       fill=0.045)
    draw_headline(c, ASSETS["run_stats"], t,
                  [22.04, 22.20, 22.56, 22.70],
                  [WHITE, WHITE, BLUE, BLUE])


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
        scene_notebook(c, t, frame)
    elif t < 10.0:
        scene_ode(c, t, frame)
    elif t < 13.5:
        scene_graph(c, t, frame)
    elif t < 17.5:
        scene_matrix(c, t, frame)
    elif t < 22.0:
        scene_geometry(c, t, frame)
    elif t < 26.0:
        scene_stats(c, t, frame)
    else:
        scene_end(c, t, frame)
    if t < 26.0:
        # Corner brand lockup sits on every product shot, then hands over to the end card.
        draw_lockup(c, 1.0)
    arr = c_surf.makeImageSnapshot().toarray(colorType=sk.ColorType.kRGB_888x_ColorType)
    return np.ascontiguousarray(arr[:, :, :3])

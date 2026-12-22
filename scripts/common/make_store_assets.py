#!/usr/bin/env python3
"""Frame the captured dark app screens for Myket and the English reference.

Input:  docs/store/captures/fa-dark/*.png and en-dark/*.png, produced by
        `INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart`
        in app/.
Output: docs/store/myket/screenshots/<scene>.png        (Persian, primary)
        docs/store/myket/screenshots/en/<scene>.png     (English reference)
        docs/store/myket/icon/*.png
        docs/store/myket/banner/*.png
        docs/ui/screenshots/phase-8/contact-sheet.png

The framing is dark-only: the charcoal app palette, a deep technical grid, one
indigo accent and captured screens inside a device frame. Only the framing is
drawn here; every app pixel comes from the widget-tree capture.

Persian captions use Vazirmatn with libraqm shaping; if Raqm is missing the
script stops instead of drawing disconnected letters.

    python3 scripts/common/make_store_assets.py
"""

from __future__ import annotations

import json
import pathlib
import shutil

from PIL import Image, ImageDraw, ImageFilter, ImageOps

ROOT = pathlib.Path(__file__).resolve().parents[2]
CAPTURES = ROOT / "docs" / "store" / "captures"
STORE = ROOT / "docs" / "store" / "myket"
OUT = STORE / "screenshots"
UI_SHOTS = ROOT / "docs" / "ui" / "screenshots" / "phase-8"
APP = ROOT / "app"

FONT_BOLD = APP / "assets" / "fonts" / "Vazirmatn-Bold.ttf"
FONT_MEDIUM = APP / "assets" / "fonts" / "Vazirmatn-Medium.ttf"
FONT_DISPLAY = APP / "assets" / "fonts" / "SpaceGrotesk.ttf"

# Dark-only frame palette, matched to the charcoal app surfaces.
BASE = "#090B10"
SURFACE = "#11141B"
PANEL = "#171B24"
GRID = "#12151D"
GRID_MAJOR = "#1A1F2B"
BORDER = "#2B3242"
BORDER_SOFT = "#1B202B"
INK = "#F1F4FA"
BODY = "#B6BFCE"
MUTED = "#7C8699"
ACCENT = "#7482FF"
ACCENT_DEEP = "#3E4EC9"
ACCENT_SOFT = "#AEB7FF"
BLACK = "#000000"
FRAME = "#161A23"

CANVAS = (1080, 1920)
SCREEN_WIDTH = 700
SCREEN_TOP = 376
CAPTION_SIZE = 56
CAPTION_MIN = 42
CAPTION_LINES = 2
CAPTION_TOP = 166
CAPTION_MARGIN = 78

CAPTIONS = ROOT / "scripts" / "common" / "store_captions.json"


def _load_groups() -> list[dict]:
    data = json.loads(CAPTIONS.read_text(encoding="utf-8"))
    return [data["persian"], data["english"]]


def require_raqm() -> None:
    from PIL import features

    if not features.check("raqm"):
        raise SystemExit(
            "Pillow was built without libraqm, so Persian captions would be "
            "disconnected. Install libraqm and rerun."
        )


def _rgb(value: str) -> tuple[int, int, int]:
    value = value.lstrip("#")
    return tuple(int(value[i : i + 2], 16) for i in (0, 2, 4))


def _rgba(value: str, alpha: int = 255) -> tuple[int, int, int, int]:
    return (*_rgb(value), alpha)


def font(path: pathlib.Path, size: int):
    from PIL import ImageFont

    return ImageFont.truetype(str(path), size)


def grid_background(
    size: tuple[int, int],
    fill: str = BASE,
    line: str = GRID,
    step: int = 56,
    major_line: str = GRID_MAJOR,
    major_every: int = 4,
) -> Image.Image:
    """A dark technical grid: fine cells with a heavier coordinate every N."""
    image = Image.new("RGB", size, fill)
    draw = ImageDraw.Draw(image)
    for x in range(step, size[0], step):
        heavy = (x // step) % major_every == 0
        draw.line(
            (x, 0, x, size[1]),
            fill=major_line if heavy else line,
            width=1,
        )
    for y in range(step, size[1], step):
        heavy = (y // step) % major_every == 0
        draw.line(
            (0, y, size[0], y),
            fill=major_line if heavy else line,
            width=1,
        )
    return image


def soft_glow(
    canvas: Image.Image,
    box: tuple[int, int, int, int],
    color: str,
    strength: float = 0.30,
) -> None:
    """Composite one restrained radial lift inside box, clipped to the canvas."""
    x0, y0, x1, y1 = box
    x0 = max(0, x0)
    y0 = max(0, y0)
    x1 = min(canvas.width, x1)
    y1 = min(canvas.height, y1)
    width, height = x1 - x0, y1 - y0
    if width <= 0 or height <= 0:
        return
    mask = ImageOps.invert(Image.radial_gradient("L")).resize(
        (width, height), Image.LANCZOS
    )
    mask = mask.point(lambda value: int(value * strength))
    layer = Image.new("RGBA", (width, height), _rgba(color))
    layer.putalpha(mask)
    canvas.alpha_composite(layer, (x0, y0))


def tinted_mark(height: int, color: str = ACCENT, opacity: float = 1.0) -> Image.Image:
    """The infinity mark, resized and flat-tinted to a frame colour."""
    mark = Image.open(APP / "assets" / "branding" / "infinit-mark.png")
    mark = mark.convert("RGBA")
    width = round(height * mark.width / mark.height)
    mark = mark.resize((width, height), Image.LANCZOS)
    tint = Image.new("RGBA", mark.size, _rgba(color))
    alpha = mark.getchannel("A")
    if opacity < 1.0:
        alpha = alpha.point(lambda value: int(value * opacity))
    tint.putalpha(alpha)
    return tint


_brand_mark = tinted_mark


def place_ghost_mark(
    canvas: Image.Image,
    height: int,
    x: int,
    y: int,
    *,
    opacity: float = 0.07,
    color: str = ACCENT,
) -> None:
    mark = tinted_mark(height, color, opacity)
    layer = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    layer.paste(mark, (x, y), mark)
    canvas.alpha_composite(layer)


def brand_lockup(
    canvas: Image.Image,
    x: int,
    y: int,
    *,
    mark_height: int = 36,
    text_size: int = 24,
    align: str = "left",
    color: str = INK,
) -> int:
    """Draw the infinity mark and wordmark; returns the lockup width."""
    mark = tinted_mark(mark_height, ACCENT)
    face = font(FONT_DISPLAY, text_size)
    gap = round(mark_height * 0.34)
    measure = ImageDraw.Draw(canvas)
    text_width = measure.textlength("infinit", font=face)
    total = round(mark.width + gap + text_width)
    left = int(x if align == "left" else x - total)
    canvas.alpha_composite(mark, (left, y))
    ImageDraw.Draw(canvas).text(
        (left + mark.width + gap, y + mark_height / 2),
        "infinit",
        font=face,
        fill=color,
        anchor="lm",
    )
    return total


def vertical_gradient(
    size: tuple[int, int], top: str, bottom: str
) -> Image.Image:
    width, height = size
    top_rgb = _rgb(top)
    bottom_rgb = _rgb(bottom)
    strip = Image.new("RGB", (1, max(1, height)))
    for y in range(max(1, height)):
        mix = y / max(1, height - 1)
        strip.putpixel(
            (0, y),
            tuple(
                round(top_rgb[i] + (bottom_rgb[i] - top_rgb[i]) * mix)
                for i in range(3)
            ),
        )
    return strip.resize((width, height), Image.BILINEAR)


def _device_metrics(width: int) -> tuple[int, int, int, int]:
    pad = max(7, round(width * 0.015))
    margin = max(22, round(width * 0.095))
    radius = max(14, round(width * 0.082))
    outline = max(2, round(width * 0.004))
    return pad, margin, radius, outline


def phone_panel(shot: Image.Image, width: int, radius_ratio: float | None = None) -> Image.Image:
    """A dark device frame around a real captured screen, shadow included."""
    pad, margin, radius, outline = _device_metrics(width)
    if radius_ratio is not None:
        radius = max(10, round(width * radius_ratio))
    height = round(width * shot.height / shot.width)
    body_w = width + pad * 2
    body_h = height + pad * 2
    canvas = Image.new("RGBA", (body_w + margin * 2, body_h + margin * 2), (0, 0, 0, 0))

    # Side keys sit behind the body so they read as part of the enclosure.
    key_w = max(3, round(width * 0.015))
    key_h = max(18, round(width * 0.105))
    key_x = margin + body_w - 2
    draw = ImageDraw.Draw(canvas)
    draw.rounded_rectangle(
        (key_x, margin + round(body_h * 0.19), key_x + key_w, margin + round(body_h * 0.19) + key_h),
        radius=key_w,
        fill=_rgba(BORDER),
    )
    draw.rounded_rectangle(
        (margin - key_w + 2, margin + round(body_h * 0.22), margin + 1, margin + round(body_h * 0.22) + round(key_h * 0.72)),
        radius=key_w,
        fill=_rgba(BORDER),
    )

    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        (
            margin - outline,
            margin + margin * 0.45,
            margin + body_w + outline,
            margin + body_h + margin * 0.55,
        ),
        radius=radius + pad,
        fill=(0, 0, 0, 185),
    )
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(max(10, margin * 0.45))))

    body_gradient = vertical_gradient((body_w, body_h), "#2A3040", PANEL).convert("RGBA")
    body_mask = Image.new("L", (body_w, body_h), 0)
    ImageDraw.Draw(body_mask).rounded_rectangle(
        (0, 0, body_w - 1, body_h - 1), radius=radius + pad, fill=255
    )
    body_gradient.putalpha(body_mask)
    canvas.alpha_composite(body_gradient, (margin, margin))

    draw = ImageDraw.Draw(canvas)
    draw.rounded_rectangle(
        (margin, margin, margin + body_w - 1, margin + body_h - 1),
        radius=radius + pad,
        outline=_rgba(BORDER),
        width=outline,
    )

    screen = shot.convert("RGB").resize((width, height), Image.LANCZOS).convert("RGBA")
    screen_mask = Image.new("L", (width, height), 0)
    ImageDraw.Draw(screen_mask).rounded_rectangle(
        (0, 0, width - 1, height - 1), radius=radius, fill=255
    )
    screen.putalpha(screen_mask)
    canvas.alpha_composite(screen, (margin + pad, margin + pad))

    # A single top rim highlight, not a second outline all the way around.
    draw = ImageDraw.Draw(canvas)
    draw.line(
        (
            margin + radius + pad,
            margin + 1,
            margin + body_w - radius - pad,
            margin + 1,
        ),
        fill=_rgba("#46506A"),
        width=max(1, outline),
    )
    return canvas


_device_panel = phone_panel


def paste_phone(
    canvas: Image.Image,
    shot: Image.Image,
    width: int,
    center_x: float,
    *,
    screen_top: int | None = None,
    center_y: float | None = None,
    angle: float = 0.0,
) -> Image.Image:
    """Composite a framed phone by screen top (upright) or rotation centre."""
    panel = phone_panel(shot, width)
    if angle:
        panel = panel.rotate(angle, resample=Image.BICUBIC, expand=True)
    if screen_top is not None and not angle:
        pad, margin, _, _ = _device_metrics(width)
        x = round(center_x - panel.width / 2)
        y = round(screen_top - pad - margin)
    else:
        assert center_y is not None
        x = round(center_x - panel.width / 2)
        y = round(center_y - panel.height / 2)
    canvas.alpha_composite(panel, (x, y))
    return panel


def window_panel(shot: Image.Image, width: int, radius_ratio: float = 0.018) -> Image.Image:
    """A desktop capture with rounded corners, a thin rim and a soft shadow."""
    height = round(width * shot.height / shot.width)
    margin = max(26, round(width * 0.05))
    radius = max(12, round(width * radius_ratio))
    canvas = Image.new("RGBA", (width + margin * 2, height + margin * 2), (0, 0, 0, 0))
    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        (margin - 4, margin + margin * 0.42, margin + width + 4, margin + height + margin * 0.55),
        radius=radius + 4,
        fill=(0, 0, 0, 190),
    )
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(max(10, margin * 0.4))))
    screen = shot.convert("RGB").resize((width, height), Image.LANCZOS).convert("RGBA")
    mask = Image.new("L", (width, height), 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, width - 1, height - 1), radius=radius, fill=255
    )
    screen.putalpha(mask)
    canvas.alpha_composite(screen, (margin, margin))
    ImageDraw.Draw(canvas).rounded_rectangle(
        (margin, margin, margin + width - 1, margin + height - 1),
        radius=radius,
        outline=_rgba(BORDER),
        width=max(2, round(width * 0.0018)),
    )
    return canvas


def draw_backplate(
    canvas: Image.Image,
    box: tuple[int, int, int, int],
    radius: int,
    offset: tuple[int, int] = (18, 20),
) -> None:
    """A quiet accent outline offset behind a device or window."""
    x0, y0, x1, y1 = box
    ox, oy = offset
    layer = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    draw.rounded_rectangle(
        (x0 + ox, y0 + oy, x1 + ox, y1 + oy),
        radius=radius,
        fill=_rgba(ACCENT_DEEP, 26),
        outline=_rgba(ACCENT, 92),
        width=2,
    )
    canvas.alpha_composite(layer)


def _wrap_lines(
    draw: ImageDraw.ImageDraw,
    text: str,
    face,
    width: int,
    rtl: bool,
) -> list[str]:
    direction = "rtl" if rtl else "ltr"
    language = "fa" if rtl else "en"
    words = text.split()
    lines: list[str] = []
    current = ""
    for word in words:
        candidate = f"{current} {word}".strip()
        measured = draw.textlength(
            candidate, font=face, direction=direction, language=language
        )
        if current and measured > width:
            lines.append(current)
            current = word
        else:
            current = candidate
    if current:
        lines.append(current)
    return lines


def fit_caption(
    draw: ImageDraw.ImageDraw,
    text: str,
    rtl: bool,
    width: int,
) -> tuple[object, list[str], int]:
    """Largest single-family size that stays within two lines and the margin."""
    family = FONT_BOLD if rtl else FONT_DISPLAY
    direction = "rtl" if rtl else "ltr"
    language = "fa" if rtl else "en"
    fallback = None
    for size in range(CAPTION_SIZE, CAPTION_MIN - 1, -2):
        face = font(family, size)
        lines = _wrap_lines(draw, text, face, width, rtl)
        widest = max(
            (
                draw.textlength(
                    line, font=face, direction=direction, language=language
                )
                for line in lines
            ),
            default=0,
        )
        if len(lines) <= CAPTION_LINES and widest <= width:
            return face, lines, size
        fallback = (face, lines, size)
    assert fallback is not None
    return fallback


def draw_caption(
    canvas: Image.Image,
    text: str,
    rtl: bool,
    *,
    top: int,
    margin: int,
    max_width: int,
    accent: bool = True,
) -> int:
    draw = ImageDraw.Draw(canvas)
    face, lines, size = fit_caption(draw, text, rtl, max_width)
    direction = "rtl" if rtl else "ltr"
    language = "fa" if rtl else "en"
    line_height = round(size * 1.36)
    y = top
    for line in lines:
        if rtl:
            draw.text(
                (canvas.width - margin, y),
                line,
                font=face,
                fill=INK,
                direction=direction,
                language=language,
                anchor="ra",
            )
        else:
            draw.text(
                (margin, y),
                line,
                font=face,
                fill=INK,
                direction=direction,
                language=language,
                anchor="la",
            )
        y += line_height
    if accent:
        rule_y = y + 8
        if rtl:
            draw.rounded_rectangle(
                (canvas.width - margin - 88, rule_y, canvas.width - margin, rule_y + 5),
                radius=2,
                fill=_rgba(ACCENT),
            )
        else:
            draw.rounded_rectangle(
                (margin, rule_y, margin + 88, rule_y + 5),
                radius=2,
                fill=_rgba(ACCENT),
            )
        y = rule_y + 5
    return y


def store_shot(
    raw: Image.Image,
    caption: str,
    rtl: bool,
    index: int,
    total: int,
) -> Image.Image:
    canvas = grid_background(CANVAS).convert("RGBA")
    soft_glow(canvas, (80, 190, 1000, 1660), "#2D3A94", 0.40)
    place_ghost_mark(canvas, 430, 640, 1410, opacity=0.055)

    header_y = 62
    if rtl:
        brand_lockup(
            canvas,
            CANVAS[0] - CAPTION_MARGIN,
            header_y,
            mark_height=40,
            text_size=29,
            align="right",
        )
        ImageDraw.Draw(canvas).text(
            (CAPTION_MARGIN, header_y + 20),
            f"{index:02d} / {total:02d}",
            font=font(FONT_DISPLAY, 24),
            fill=_rgba(MUTED),
            anchor="lm",
        )
    else:
        brand_lockup(
            canvas,
            CAPTION_MARGIN,
            header_y,
            mark_height=40,
            text_size=29,
            align="left",
        )
        ImageDraw.Draw(canvas).text(
            (CANVAS[0] - CAPTION_MARGIN, header_y + 20),
            f"{index:02d} / {total:02d}",
            font=font(FONT_DISPLAY, 24),
            fill=_rgba(MUTED),
            anchor="rm",
        )

    draw_caption(
        canvas,
        caption,
        rtl,
        top=CAPTION_TOP,
        margin=CAPTION_MARGIN,
        max_width=CANVAS[0] - CAPTION_MARGIN * 2,
    )

    pad, margin, radius, _ = _device_metrics(SCREEN_WIDTH)
    screen_h = round(SCREEN_WIDTH * raw.height / raw.width)
    body_w = SCREEN_WIDTH + pad * 2
    body_h = screen_h + pad * 2
    body_top = SCREEN_TOP - pad
    draw_backplate(
        canvas,
        (
            (CANVAS[0] - body_w) // 2,
            body_top,
            (CANVAS[0] + body_w) // 2,
            body_top + body_h,
        ),
        radius + pad,
        offset=(16, 18),
    )
    paste_phone(
        canvas,
        raw,
        SCREEN_WIDTH,
        CANVAS[0] / 2,
        screen_top=SCREEN_TOP,
    )
    return canvas.convert("RGB")


def build_screens() -> dict[str, list[pathlib.Path]]:
    OUT.mkdir(parents=True, exist_ok=True)
    for folder in (OUT, OUT / "en"):
        folder.mkdir(parents=True, exist_ok=True)
        for stale in folder.glob("*.png"):
            stale.unlink()
    legacy = OUT / "dark"
    if legacy.exists():
        shutil.rmtree(legacy)
    written: dict[str, list[pathlib.Path]] = {}
    for group in _load_groups():
        raw_dir = CAPTURES / group["captures"]
        out_dir = OUT if group["out"] == "." else OUT / group["out"]
        out_dir.mkdir(parents=True, exist_ok=True)
        paths: list[pathlib.Path] = []
        total = len(group["scenes"])
        for index, scene in enumerate(group["scenes"], start=1):
            shot = Image.open(raw_dir / f"{scene['shot']}.png")
            target = out_dir / f"{scene['out']}.png"
            store_shot(shot, scene["caption"], rtl=group["rtl"], index=index, total=total).save(
                target, optimize=True
            )
            paths.append(target)
        written[group["captures"]] = paths
    return written


def build_icon() -> list[pathlib.Path]:
    icon_dir = STORE / "icon"
    icon_dir.mkdir(parents=True, exist_ok=True)
    written = []
    for size in (512, 1024):
        source = APP / "assets" / "branding" / f"infinit-icon-{size}.png"
        target = icon_dir / f"icon-{size}.png"
        shutil.copyfile(source, target)
        written.append(target)
    return written


def build_banner() -> list[pathlib.Path]:
    banner_dir = STORE / "banner"
    banner_dir.mkdir(parents=True, exist_ok=True)
    size = (1280, 640)
    canvas = grid_background(size).convert("RGBA")
    soft_glow(canvas, (760, -120, 1360, 640), "#31409E", 0.45)
    place_ghost_mark(canvas, 520, 820, 300, opacity=0.07)

    brand_lockup(canvas, 72, 48, mark_height=44, text_size=32)

    draw = ImageDraw.Draw(canvas)
    draw.text(
        (68, 138),
        "Exact answers.",
        font=font(FONT_DISPLAY, 66),
        fill=INK,
    )
    draw.text(
        (68, 214),
        "Every step.",
        font=font(FONT_DISPLAY, 66),
        fill=INK,
    )
    draw.rounded_rectangle((72, 306, 166, 312), radius=3, fill=_rgba(ACCENT))
    draw.text(
        (72, 340),
        "Differential equations, calculus",
        font=font(FONT_DISPLAY, 25),
        fill=BODY,
    )
    draw.text(
        (72, 378),
        "and linear algebra, step by step.",
        font=font(FONT_DISPLAY, 25),
        fill=BODY,
    )
    draw.text(
        (72, 452),
        "Linux  ·  Windows  ·  Android",
        font=font(FONT_DISPLAY, 21),
        fill=INK,
    )
    draw.text(
        (72, 492),
        "Offline. No account. No cloud.",
        font=font(FONT_DISPLAY, 20),
        fill=ACCENT_SOFT,
    )

    shot = Image.open(CAPTURES / "en-dark" / "02-result.png")
    phone_w = 236
    pad, margin, radius, _ = _device_metrics(phone_w)
    screen_h = round(phone_w * shot.height / shot.width)
    body_w = phone_w + pad * 2
    body_h = screen_h + pad * 2
    screen_top = 58
    body_top = screen_top - pad
    draw_backplate(
        canvas,
        (
            1090 - body_w // 2,
            body_top,
            1090 + body_w // 2,
            body_top + body_h,
        ),
        radius + pad,
        offset=(14, 16),
    )
    paste_phone(canvas, shot, phone_w, 1090, screen_top=screen_top)

    target = banner_dir / "social-preview-1280x640.png"
    canvas.convert("RGB").save(target, optimize=True)
    return [target]


def tilted(shot: Image.Image, width: int, angle: float) -> Image.Image:
    return phone_panel(shot, width).rotate(
        angle, resample=Image.BICUBIC, expand=True
    )


def build_contact_sheet(
    screens: list[pathlib.Path], title: str
) -> pathlib.Path:
    UI_SHOTS.mkdir(parents=True, exist_ok=True)
    columns, gap, margin = 5, 22, 56
    thumb_w, thumb_h = 228, 405
    rows = (len(screens) + columns - 1) // columns
    title_h = 116
    width = margin * 2 + columns * thumb_w + (columns - 1) * gap
    height = title_h + rows * thumb_h + (rows - 1) * gap + margin
    sheet = grid_background((width, height), step=48).convert("RGBA")
    soft_glow(sheet, (width - 520, -160, width + 160, 420), "#2D3A94", 0.35)
    draw = ImageDraw.Draw(sheet)
    brand_lockup(sheet, margin, 34, mark_height=34, text_size=26)
    draw.text(
        (width - margin, 52),
        title,
        font=font(FONT_DISPLAY, 22),
        fill=MUTED,
        anchor="rm",
    )
    for index, path in enumerate(screens):
        row, col = divmod(index, columns)
        x = margin + col * (thumb_w + gap)
        y = title_h + row * (thumb_h + gap)
        image = Image.open(path).convert("RGB").resize((thumb_w, thumb_h), Image.LANCZOS)
        mask = Image.new("L", (thumb_w, thumb_h), 0)
        ImageDraw.Draw(mask).rounded_rectangle(
            (0, 0, thumb_w - 1, thumb_h - 1), radius=16, fill=255
        )
        sheet.paste(image, (x, y), mask)
        ImageDraw.Draw(sheet).rounded_rectangle(
            (x, y, x + thumb_w - 1, y + thumb_h - 1),
            radius=16,
            outline=_rgba(BORDER),
            width=1,
        )
    target = UI_SHOTS / "contact-sheet.png"
    sheet.convert("RGB").save(target, optimize=True)
    stale = UI_SHOTS / "contact-sheet-dark.png"
    if stale.exists():
        stale.unlink()
    return target


def main() -> None:
    require_raqm()
    groups = _load_groups()
    missing = []
    for group in groups:
        raw_dir = CAPTURES / group["captures"]
        for scene in group["scenes"]:
            if not (raw_dir / f"{scene['shot']}.png").exists():
                missing.append(f"{group['captures']}/{scene['shot']}.png")
    if missing:
        raise SystemExit(
            "Raw captures are missing: "
            + ", ".join(missing)
            + "\nRun INFINIT_CAPTURE=1 flutter test --no-pub "
            "test/store_screens_test.dart in app/ first."
        )
    screens = build_screens()
    icons = build_icon()
    banners = build_banner()
    sheet = build_contact_sheet(
        screens["fa-dark"], "Store screens · Persian"
    )
    written = (
        [path for paths in screens.values() for path in paths]
        + icons
        + banners
        + [sheet]
    )
    for path in written:
        print(path.relative_to(ROOT))


if __name__ == "__main__":
    main()

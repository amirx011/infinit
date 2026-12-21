#!/usr/bin/env python3
"""Frame the captured app screens for Myket and the Persian store listing.

Input:  docs/store/captures/fa-light/*.png and fa-dark/*.png, produced by
        `INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart`
        in app/.
Output: docs/store/myket/screenshots/<scene>.png        (Persian, primary)
        docs/store/myket/screenshots/dark/<scene>.png   (Persian, dark)
        docs/store/myket/screenshots/en/<scene>.png     (English reference)
        docs/store/myket/icon/*.png
        docs/store/myket/banner/*.png
        docs/ui/screenshots/phase-8/contact-sheet*.png

Everything is drawn from the same palette as the app, so the frames cannot
drift from the product. Persian captions use Vazirmatn with libraqm shaping;
if Raqm is missing the script stops instead of drawing disconnected letters.

    python3 scripts/common/make_store_assets.py
"""

from __future__ import annotations

import json
import pathlib
import shutil

from PIL import Image, ImageDraw, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parents[2]
CAPTURES = ROOT / "docs" / "store" / "captures"
STORE = ROOT / "docs" / "store" / "myket"
OUT = STORE / "screenshots"
UI_SHOTS = ROOT / "docs" / "ui" / "screenshots" / "phase-8"
APP = ROOT / "app"

FONT_BOLD = APP / "assets" / "fonts" / "Vazirmatn-Bold.ttf"
FONT_MEDIUM = APP / "assets" / "fonts" / "Vazirmatn-Medium.ttf"
FONT_DISPLAY = APP / "assets" / "fonts" / "SpaceGrotesk.ttf"

INK = "#0F1B33"
ACCENT = "#4455F2"
PAPER = "#F5F7FB"
GRID = "#E6EBF4"
AXIS = "#D5DDEB"
MUTED = "#5B6B84"
BLACK = "#000000"
FRAME = "#0B0E14"

CANVAS = (1080, 1920)
SCREEN = (760, 1645)
SCREEN_TOP = 252
CAPTION_SIZE = 50
CAPTION_LINES = 2

CAPTIONS = ROOT / "scripts" / "common" / "store_captions.json"


def _load_groups() -> list[dict]:
    data = json.loads(CAPTIONS.read_text(encoding="utf-8"))
    return [data["persian"], data["persian_dark"], data["english"]]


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


def font(path: pathlib.Path, size: int):
    from PIL import ImageFont

    return ImageFont.truetype(str(path), size)


def grid_background(
    size: tuple[int, int],
    fill: str = PAPER,
    line: str = GRID,
    step: int = 72,
) -> Image.Image:
    """Square graph paper, the same motif as the launcher tile."""
    image = Image.new("RGB", size, fill)
    draw = ImageDraw.Draw(image)
    for x in range(step, size[0], step):
        draw.line((x, 0, x, size[1]), fill=line, width=1)
    for y in range(step, size[1], step):
        draw.line((0, y, size[0], y), fill=line, width=1)
    return image


def wrap(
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
        if current and measured > width and len(lines) < CAPTION_LINES - 1:
            lines.append(current)
            current = word
        else:
            current = candidate
    if current:
        lines.append(current)
    return lines


def caption_block(
    image: Image.Image,
    text: str,
    rtl: bool,
    top: int,
    margin: int,
    max_width: int,
) -> None:
    draw = ImageDraw.Draw(image)
    face = font(FONT_BOLD if rtl else FONT_DISPLAY, CAPTION_SIZE)
    direction = "rtl" if rtl else "ltr"
    language = "fa" if rtl else "en"
    lines = wrap(draw, text, face, max_width, rtl)
    line_height = int(CAPTION_SIZE * 1.45)
    y = top
    for line in lines:
        if rtl:
            draw.text(
                (CANVAS[0] - margin, y),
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
    rule_y = min(y + 12, 218)
    if rtl:
        draw.rounded_rectangle(
            (CANVAS[0] - margin - 96, rule_y, CANVAS[0] - margin, rule_y + 6),
            radius=3,
            fill=ACCENT,
        )
    else:
        draw.rounded_rectangle(
            (margin, rule_y, margin + 96, rule_y + 6), radius=3, fill=ACCENT
        )


def paste_screen(
    canvas: Image.Image, shot: Image.Image, box: tuple[int, int, int, int]
) -> None:
    """Draws a plain vector phone frame around the screenshot."""
    left, top, right, bottom = box
    width = right - left
    radius = max(12, round(width * 0.06))
    ring = max(3, round(width * 0.012))
    frame = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        (left - ring, top + ring, right + ring, bottom + ring * 3),
        radius=radius + ring,
        fill=(15, 27, 51, 40),
    )
    frame.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(ring * 1.6)))

    screen = shot.convert("RGB")
    screen = screen.resize((right - left, bottom - top), Image.LANCZOS)
    mask = Image.new("L", screen.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, screen.width - 1, screen.height - 1), radius=radius, fill=255
    )
    frame.paste(screen, (left, top), mask)

    ImageDraw.Draw(frame).rounded_rectangle(
        (left - ring, top - ring, right + ring, bottom + ring),
        radius=radius + ring,
        outline=FRAME,
        width=ring,
    )
    canvas.alpha_composite(frame)


def store_shot(raw: Image.Image, caption: str, rtl: bool) -> Image.Image:
    canvas = grid_background(CANVAS).convert("RGBA")
    caption_block(canvas, caption, rtl, 62, 72, 936)
    width, height = SCREEN
    left = (CANVAS[0] - width) // 2
    paste_screen(canvas, raw, (left, SCREEN_TOP, left + width, SCREEN_TOP + height))
    return canvas.convert("RGB")


def build_screens() -> dict[str, list[pathlib.Path]]:
    OUT.mkdir(parents=True, exist_ok=True)
    # Old scene names must not survive a renamed or dropped scene.
    for folder in (OUT, OUT / "dark", OUT / "en"):
        folder.mkdir(parents=True, exist_ok=True)
        for stale in folder.glob("*.png"):
            stale.unlink()
    written: dict[str, list[pathlib.Path]] = {}
    for group in _load_groups():
        raw_dir = CAPTURES / group["captures"]
        out_dir = OUT if group["out"] == "." else OUT / group["out"]
        out_dir.mkdir(parents=True, exist_ok=True)
        paths: list[pathlib.Path] = []
        for scene in group["scenes"]:
            shot = Image.open(raw_dir / f"{scene['shot']}.png")
            target = out_dir / f"{scene['out']}.png"
            store_shot(shot, scene["caption"], rtl=group["rtl"]).save(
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
    canvas = grid_background(size, fill=BLACK, line="#15171F").convert("RGBA")
    draw = ImageDraw.Draw(canvas)

    mark = Image.open(APP / "assets" / "branding" / "infinit-mark.png").convert(
        "RGBA"
    )
    mark = mark.resize((200, 100), Image.LANCZOS)
    tint = Image.new("RGBA", mark.size, (*_rgb(ACCENT), 255))
    tint.putalpha(mark.getchannel("A"))
    canvas.alpha_composite(tint, (72, 78))

    draw.text(
        (72, 204), "infinit", font=font(FONT_DISPLAY, 82), fill="white"
    )
    draw.text(
        (74, 318),
        "Exact answers, steps and graphs.",
        font=font(FONT_DISPLAY, 28),
        fill="#A8B6CC",
    )
    draw.text(
        (74, 358),
        "Differential equations, calculus, linear algebra.",
        font=font(FONT_DISPLAY, 24),
        fill="#A8B6CC",
    )
    draw.text(
        (74, 394),
        "Offline on Linux, Windows and Android.",
        font=font(FONT_DISPLAY, 24),
        fill="#A8B6CC",
    )
    draw.rounded_rectangle((74, 448, 170, 454), radius=3, fill=ACCENT)

    shot = Image.open(CAPTURES / "en-dark" / "02-result.png")
    width, height = 262, 567
    left, top = 940, 40
    paste_screen(canvas, shot, (left, top, left + width, top + height))

    target = banner_dir / "social-preview-1280x640.png"
    canvas.convert("RGB").save(target, optimize=True)
    return [target]


def phone_panel(
    shot: Image.Image, width: int, radius_ratio: float = 0.08
) -> Image.Image:
    """A standalone phone frame for the README composite."""
    height = round(width * shot.height / shot.width)
    ring = max(4, round(width * 0.012))
    margin = ring * 5
    canvas = Image.new(
        "RGBA", (width + margin * 2, height + margin * 2), (0, 0, 0, 0)
    )
    radius = max(10, round(width * radius_ratio))
    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        (
            margin - ring,
            margin + ring * 3,
            margin + width + ring,
            margin + height + ring * 5,
        ),
        radius=radius + ring,
        fill=(0, 0, 0, 150),
    )
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(ring * 2.2)))

    screen = shot.convert("RGB").resize((width, height), Image.LANCZOS)
    mask = Image.new("L", screen.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, width - 1, height - 1), radius=radius, fill=255
    )
    canvas.paste(screen, (margin, margin), mask)
    ImageDraw.Draw(canvas).rounded_rectangle(
        (margin - ring, margin - ring, margin + width + ring, margin + height + ring),
        radius=radius + ring,
        outline="#2A2E3A",
        width=ring,
    )
    return canvas


def tilted(shot: Image.Image, width: int, angle: float) -> Image.Image:
    return phone_panel(shot, width).rotate(
        angle, resample=Image.BICUBIC, expand=True
    )


def build_contact_sheet(
    screens: list[pathlib.Path], title: str, *, dark: bool
) -> pathlib.Path:
    UI_SHOTS.mkdir(parents=True, exist_ok=True)
    columns, gap, margin = 4, 24, 48
    thumb_w = 270
    thumb_h = 480
    rows = (len(screens) + columns - 1) // columns
    title_h = 96
    width = margin * 2 + columns * thumb_w + (columns - 1) * gap
    height = title_h + margin + rows * thumb_h + (rows - 1) * gap + margin
    sheet = Image.new("RGB", (width, height), BLACK if dark else PAPER)
    draw = ImageDraw.Draw(sheet)
    draw.text(
        (margin, 28),
        title,
        font=font(FONT_DISPLAY, 30),
        fill="#E7ECF5" if dark else INK,
    )
    for index, path in enumerate(screens):
        row, col = divmod(index, columns)
        x = margin + col * (thumb_w + gap)
        y = title_h + row * (thumb_h + gap)
        image = Image.open(path).resize((thumb_w, thumb_h), Image.LANCZOS)
        sheet.paste(image, (x, y))
        draw.rounded_rectangle(
            (x, y, x + thumb_w - 1, y + thumb_h - 1),
            radius=10,
            outline="#2A2E3A" if dark else AXIS,
            width=1,
        )
    target = UI_SHOTS / ("contact-sheet-dark.png" if dark else "contact-sheet.png")
    sheet.save(target, optimize=True)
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
        screens["fa-light"], "infinit  -  store screens, Persian set", dark=False
    )
    sheet_dark = build_contact_sheet(
        screens["fa-dark"], "infinit  -  store screens, Persian dark set", dark=True
    )
    written = (
        [path for paths in screens.values() for path in paths]
        + icons
        + banners
        + [sheet, sheet_dark]
    )
    for path in written:
        print(path.relative_to(ROOT))


if __name__ == "__main__":
    main()

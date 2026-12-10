#!/usr/bin/env python3
"""Frame the captured app screens for Myket, the README and the social card.

Input:  docs/store/myket/screenshots/raw/*.png, produced by
        `INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart`
        in app/.
Output: docs/store/myket/screenshots/<scene>.png   (Persian, primary)
        docs/store/myket/screenshots/en/<scene>.png (English, secondary)
        docs/store/myket/icon/*.png
        docs/store/myket/banner/*.png
        docs/images/overview.png, answer.png, scan.png, ink.png
        docs/ui/screenshots/phase-8/contact-sheet.png

Everything is drawn from the same palette as the app, so the frames cannot
drift from the product. Persian captions use Vazirmatn with libraqm shaping;
if Raqm is missing the script stops instead of drawing disconnected letters.

    python3 scripts/make_store_assets.py
"""

from __future__ import annotations

import json
import pathlib
import shutil

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[1]
RAW = ROOT / "docs" / "store" / "myket" / "screenshots" / "raw"
STORE = ROOT / "docs" / "store" / "myket"
OUT = STORE / "screenshots"
IMAGES = ROOT / "docs" / "images"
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

CAPTIONS = STORE / "captions.json"


def _load_captions() -> tuple[list[dict], list[dict], list[dict]]:
    data = json.loads(CAPTIONS.read_text(encoding="utf-8"))
    return data["persian"], data["persian_dark"], data["english"]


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


def font(path: pathlib.Path, size: int) -> ImageFont.FreeTypeFont:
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
    face: ImageFont.FreeTypeFont,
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


def build_screens() -> list[pathlib.Path]:
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "en").mkdir(exist_ok=True)
    (OUT / "dark").mkdir(exist_ok=True)
    persian, dark, english = _load_captions()
    written: list[pathlib.Path] = []
    for scene in persian:
        shot = Image.open(RAW / f"{scene['raw']}.png")
        target = OUT / f"{scene['out']}.png"
        store_shot(shot, scene["caption"], rtl=True).save(target, optimize=True)
        written.append(target)
    for scene in dark:
        shot = Image.open(RAW / f"{scene['raw']}.png")
        target = OUT / "dark" / f"{scene['out']}.png"
        store_shot(shot, scene["caption"], rtl=True).save(target, optimize=True)
        written.append(target)
    for scene in english:
        shot = Image.open(RAW / f"{scene['raw']}.png")
        target = OUT / "en" / f"{scene['out']}.png"
        store_shot(shot, scene["caption"], rtl=False).save(target, optimize=True)
        written.append(target)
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
        (72, 204), "Infinit Lab", font=font(FONT_DISPLAY, 82), fill="white"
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

    shot = Image.open(RAW / "en-10-result-dark.png")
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


def build_github_hero() -> pathlib.Path:
    """The first GitHub image: positioning plus one real screen per pillar."""
    size = (1680, 960)
    canvas = grid_background(size, fill=BLACK, line="#15171F").convert("RGBA")
    draw = ImageDraw.Draw(canvas)

    mark = Image.open(APP / "assets" / "branding" / "infinit-mark.png").convert(
        "RGBA"
    )
    mark = mark.resize((120, 60), Image.LANCZOS)
    tint = Image.new("RGBA", mark.size, (*_rgb(ACCENT), 255))
    tint.putalpha(mark.getchannel("A"))
    canvas.alpha_composite(tint, (64, 56))
    draw.text(
        (198, 62), "Infinit Lab", font=font(FONT_DISPLAY, 32), fill="#E7ECF5"
    )

    draw.text(
        (62, 168), "Exact answers.", font=font(FONT_DISPLAY, 68), fill="#F2F5FA"
    )
    draw.text(
        (62, 244), "Every step.", font=font(FONT_DISPLAY, 68), fill="#F2F5FA"
    )
    body = font(FONT_DISPLAY, 27)
    draw.text(
        (64, 360),
        "Differential equations, calculus",
        font=body,
        fill="#A8B6CC",
    )
    draw.text((64, 396), "and linear algebra.", font=body, fill="#A8B6CC")
    draw.text(
        (64, 464),
        "Linux  ·  Windows  ·  Android",
        font=font(FONT_DISPLAY, 21),
        fill="#A8B6CC",
    )
    draw.text(
        (64, 500),
        "Offline. No account. No cloud.",
        font=font(FONT_DISPLAY, 19),
        fill="#7C8CF8",
    )
    draw.rounded_rectangle((64, 548, 190, 554), radius=3, fill=ACCENT)

    # One real screen per pillar: steps on the desktop, the direction field,
    # and a determinant on a phone. No scanner, no feature tour.
    desktop = Image.open(RAW / "en-09-desktop-result-dark.png")
    canvas.alpha_composite(
        phone_panel(desktop, 1000, radius_ratio=0.02), (556, 110)
    )

    graph = Image.open(RAW / "en-11-desktop-graph-dark.png")
    gw, gh = graph.size
    plot = graph.crop(
        (round(gw * 0.08), round(gh * 0.36), round(gw * 0.90), round(gh * 0.90))
    )
    canvas.alpha_composite(phone_panel(plot, 430, radius_ratio=0.03), (62, 602))

    matrix = Image.open(RAW / "en-14-matrix-answer-dark.png")
    mw, mh = matrix.size
    answer = matrix.crop(
        (round(mw * 0.02), round(mh * 0.02), round(mw * 0.98), round(mh * 0.86))
    )
    phone = phone_panel(answer, 208, radius_ratio=0.04).rotate(
        4, resample=Image.BICUBIC, expand=True
    )
    canvas.alpha_composite(phone, (1408, 468))

    target = IMAGES / "overview.png"
    canvas.convert("RGB").save(target, optimize=True)
    return target


def build_mobile_composite() -> pathlib.Path:
    """One light and one dark phone, tilted, on the launcher's black paper."""
    size = (1600, 1000)
    canvas = grid_background(size, fill=BLACK, line="#15171F").convert("RGBA")
    light = Image.open(RAW / "en-02-result.png")
    dark = Image.open(RAW / "en-10-result-dark.png")
    left = tilted(light, 360, -7)
    right = tilted(dark, 360, 7)
    canvas.alpha_composite(left, (180, 70))
    canvas.alpha_composite(right, (870, 90))
    target = IMAGES / "mobile.png"
    canvas.convert("RGB").save(target, optimize=True)
    return target


def build_readme_images(screens: list[pathlib.Path]) -> list[pathlib.Path]:
    IMAGES.mkdir(parents=True, exist_ok=True)
    written = []
    # The README shows exactly two images: the positioning hero and a
    # light/dark phone pair. Everything else lives in the store sets.
    written.append(build_github_hero())
    written.append(build_mobile_composite())
    return written


def build_contact_sheet(screens: list[pathlib.Path]) -> pathlib.Path:
    UI_SHOTS.mkdir(parents=True, exist_ok=True)
    persian = [p for p in screens if p.parent == OUT]
    columns, gap, margin = 4, 24, 48
    thumb_w = 270
    thumb_h = 480
    rows = (len(persian) + columns - 1) // columns
    title_h = 96
    width = margin * 2 + columns * thumb_w + (columns - 1) * gap
    height = title_h + margin + rows * thumb_h + (rows - 1) * gap + margin
    sheet = Image.new("RGB", (width, height), PAPER)
    draw = ImageDraw.Draw(sheet)
    draw.text(
        (margin, 28),
        "Infinit Lab  -  store screens, Persian set",
        font=font(FONT_DISPLAY, 30),
        fill=INK,
    )
    for index, path in enumerate(persian):
        row, col = divmod(index, columns)
        x = margin + col * (thumb_w + gap)
        y = title_h + row * (thumb_h + gap)
        image = Image.open(path).resize((thumb_w, thumb_h), Image.LANCZOS)
        sheet.paste(image, (x, y))
        draw.rounded_rectangle(
            (x, y, x + thumb_w - 1, y + thumb_h - 1),
            radius=10,
            outline=AXIS,
            width=1,
        )
    target = UI_SHOTS / "contact-sheet.png"
    sheet.save(target, optimize=True)
    return target


def build_contact_sheet_dark(screens: list[pathlib.Path]) -> pathlib.Path:
    dark = [p for p in screens if p.parent == OUT / "dark"]
    columns, gap, margin = 4, 24, 48
    thumb_w = 270
    thumb_h = 480
    rows = (len(dark) + columns - 1) // columns
    title_h = 96
    width = margin * 2 + columns * thumb_w + (columns - 1) * gap
    height = title_h + margin + rows * thumb_h + (rows - 1) * gap + margin
    sheet = Image.new("RGB", (width, height), BLACK)
    draw = ImageDraw.Draw(sheet)
    draw.text(
        (margin, 28),
        "Infinit Lab  -  store screens, Persian dark set",
        font=font(FONT_DISPLAY, 30),
        fill="#E7ECF5",
    )
    for index, path in enumerate(dark):
        row, col = divmod(index, columns)
        x = margin + col * (thumb_w + gap)
        y = title_h + row * (thumb_h + gap)
        image = Image.open(path).resize((thumb_w, thumb_h), Image.LANCZOS)
        sheet.paste(image, (x, y))
        draw.rounded_rectangle(
            (x, y, x + thumb_w - 1, y + thumb_h - 1),
            radius=10,
            outline="#2A2E3A",
            width=1,
        )
    target = UI_SHOTS / "contact-sheet-dark.png"
    sheet.save(target, optimize=True)
    return target


def main() -> None:
    require_raqm()
    persian, dark, english = _load_captions()
    missing = [
        scene["raw"]
        for scene in persian + dark + english
        if not (RAW / f"{scene['raw']}.png").exists()
    ]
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
    readme = build_readme_images(screens)
    sheet = build_contact_sheet(screens)
    sheet_dark = build_contact_sheet_dark(screens)
    for path in screens + icons + banners + readme + [sheet, sheet_dark]:
        print(path.relative_to(ROOT))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Build the dark English GitHub images from the captured app screens.

Input:  docs/store/captures/en-dark/*.png
        docs/store/captures/en-extra/*.png
Output: docs/images/overview.png       (README hero)
        docs/images/mobile.png         (README dark phone pair)
        docs/images/github/*.png       (five phone and six desktop shots)

The gallery is eleven standalone English shots, five at phone width and six at
desktop width, no caption, so each image can be dropped into a README, an issue
or a release note on its own. Every frame is dark-only, matching the app's
charcoal palette; the captures come from the same widget-tree run as the Myket
set:

    INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart

    python3 scripts/common/make_github_assets.py
"""

from __future__ import annotations

import pathlib

from PIL import Image, ImageDraw

from make_store_assets import (
    ACCENT,
    ACCENT_SOFT,
    BODY,
    CAPTURES,
    FONT_DISPLAY,
    INK,
    _rgba,
    brand_lockup,
    draw_backplate,
    font,
    grid_background,
    phone_panel,
    place_ghost_mark,
    soft_glow,
    window_panel,
)

ROOT = pathlib.Path(__file__).resolve().parents[2]
IMAGES = ROOT / "docs" / "images"
GALLERY = IMAGES / "github"

# Five phone shots and six desktop shots, in display order. Every source is a
# dark capture; the phone row covers the everyday flow and the desktop row
# shows the wide workbenches.
PHONE_SHOTS = [
    ("en-dark", "01-home", "01-home"),
    ("en-dark", "02-result", "02-result"),
    ("en-dark", "03-graph", "03-graph"),
    ("en-dark", "04-scan", "04-scan"),
    ("en-dark", "05-ink", "05-ink"),
]
DESKTOP_SHOTS = [
    ("en-extra", "desktop-result-dark", "06-desktop-result"),
    ("en-extra", "desktop-matrix-dark", "07-desktop-matrix"),
    ("en-extra", "desktop-curve-dark", "08-desktop-curve"),
    ("en-extra", "desktop-surface-dark", "09-desktop-surface"),
    ("en-extra", "desktop-settings-dark", "10-desktop-settings"),
    ("en-extra", "desktop-notebook-dark", "11-desktop-notebook"),
]


def _require_captures() -> None:
    missing = [
        f"{folder}/{name}.png"
        for folder, name, _ in PHONE_SHOTS + DESKTOP_SHOTS
        if not (CAPTURES / folder / f"{name}.png").exists()
    ]
    if missing:
        raise SystemExit(
            "English captures are missing: "
            + ", ".join(missing)
            + "\nRun INFINIT_CAPTURE=1 flutter test --no-pub "
            "test/store_screens_test.dart in app/ first."
        )


def build_github_hero() -> pathlib.Path:
    """The first GitHub image: positioning plus the real dark workbench."""
    size = (1680, 960)
    canvas = grid_background(size).convert("RGBA")
    soft_glow(canvas, (680, -180, 1760, 900), "#2E3C99", 0.42)
    place_ghost_mark(canvas, 560, 1110, 540, opacity=0.06)

    brand_lockup(canvas, 76, 56, mark_height=42, text_size=31)

    draw = ImageDraw.Draw(canvas)
    draw.text(
        (72, 148),
        "Exact answers.",
        font=font(FONT_DISPLAY, 74),
        fill=INK,
    )
    draw.text(
        (72, 232),
        "Every step.",
        font=font(FONT_DISPLAY, 74),
        fill=INK,
    )
    body = font(FONT_DISPLAY, 27)
    draw.text(
        (76, 352),
        "Differential equations, calculus",
        font=body,
        fill=BODY,
    )
    draw.text(
        (76, 392),
        "and linear algebra, step by step.",
        font=body,
        fill=BODY,
    )
    draw.text(
        (76, 458),
        "Linux  ·  Windows  ·  Android",
        font=font(FONT_DISPLAY, 22),
        fill=INK,
    )
    draw.text(
        (76, 494),
        "Offline. No account. No cloud.",
        font=font(FONT_DISPLAY, 20),
        fill=ACCENT_SOFT,
    )
    draw.rounded_rectangle((76, 540, 170, 546), radius=3, fill=_rgba(ACCENT))

    desktop = Image.open(CAPTURES / "en-extra" / "desktop-result-dark.png")
    screen_w, screen_h = 960, round(960 * desktop.height / desktop.width)
    screen_left, screen_top = 650, 110
    window_margin = max(26, round(screen_w * 0.05))
    draw_backplate(
        canvas,
        (screen_left, screen_top, screen_left + screen_w, screen_top + screen_h),
        radius=20,
        offset=(18, 20),
    )
    window = window_panel(desktop, screen_w)
    canvas.alpha_composite(window, (screen_left - window_margin, screen_top - window_margin))

    graph = Image.open(CAPTURES / "en-dark" / "03-graph.png")
    panel = phone_panel(graph, 196).rotate(-5, resample=Image.BICUBIC, expand=True)
    canvas.alpha_composite(panel, (552 - panel.width // 2, 700 - panel.height // 2))

    IMAGES.mkdir(parents=True, exist_ok=True)
    target = IMAGES / "overview.png"
    canvas.convert("RGB").save(target, optimize=True)
    return target


def build_mobile_composite() -> pathlib.Path:
    """Two tilted dark phones on the charcoal grid: solution and field."""
    size = (1600, 1000)
    canvas = grid_background(size).convert("RGBA")
    soft_glow(canvas, (280, -120, 1320, 1000), "#2D3A94", 0.36)
    place_ghost_mark(canvas, 450, 640, 570, opacity=0.065)
    brand_lockup(canvas, 64, 46, mark_height=34, text_size=26)

    left_shot = Image.open(CAPTURES / "en-dark" / "02-result.png")
    right_shot = Image.open(CAPTURES / "en-dark" / "03-graph.png")
    left = phone_panel(left_shot, 348).rotate(-6, resample=Image.BICUBIC, expand=True)
    right = phone_panel(right_shot, 318).rotate(6, resample=Image.BICUBIC, expand=True)
    canvas.alpha_composite(left, (520 - left.width // 2, 535 - left.height // 2))
    canvas.alpha_composite(right, (1085 - right.width // 2, 555 - right.height // 2))

    IMAGES.mkdir(parents=True, exist_ok=True)
    target = IMAGES / "mobile.png"
    canvas.convert("RGB").save(target, optimize=True)
    return target


def frame_shot(shot: Image.Image) -> Image.Image:
    """A phone gallery card: dark grid, masthead and one real screen."""
    width, height = 720, 1472
    canvas = grid_background((width, height)).convert("RGBA")
    soft_glow(canvas, (60, 180, 660, 1300), "#2D3A94", 0.34)
    place_ghost_mark(canvas, 330, 360, 1080, opacity=0.055)
    brand_lockup(canvas, 44, 40, mark_height=30, text_size=23)
    ImageDraw.Draw(canvas).rounded_rectangle(
        (width - 100, 56, width - 44, 60), radius=2, fill=_rgba(ACCENT)
    )
    panel = phone_panel(shot, 552)
    canvas.alpha_composite(panel, ((width - panel.width) // 2, 92))
    return canvas.convert("RGB")


def frame_desktop_shot(shot: Image.Image) -> Image.Image:
    """A desktop gallery card: wide dark window under a small masthead."""
    width, height = 1380, 1036
    canvas = grid_background((width, height)).convert("RGBA")
    soft_glow(canvas, (120, 60, 1260, 900), "#263181", 0.30)
    place_ghost_mark(canvas, 360, 960, 700, opacity=0.05)
    brand_lockup(canvas, 100, 58, mark_height=30, text_size=23)
    ImageDraw.Draw(canvas).rounded_rectangle(
        (width - 144, 72, width - 100, 76), radius=2, fill=_rgba(ACCENT)
    )

    screen_w = 1180
    screen_left, screen_top = 100, 124
    screen_h = round(screen_w * shot.height / shot.width)
    window_margin = max(26, round(screen_w * 0.05))
    window = window_panel(shot, screen_w)
    canvas.alpha_composite(window, (screen_left - window_margin, screen_top - window_margin))
    return canvas.convert("RGB")


def build_gallery() -> list[pathlib.Path]:
    GALLERY.mkdir(parents=True, exist_ok=True)
    for stale in GALLERY.glob("*.png"):
        stale.unlink()
    written: list[pathlib.Path] = []
    for shots, framer in (
        (PHONE_SHOTS, frame_shot),
        (DESKTOP_SHOTS, frame_desktop_shot),
    ):
        for folder, name, out in shots:
            shot = Image.open(CAPTURES / folder / f"{name}.png")
            target = GALLERY / f"{out}.png"
            framer(shot).save(target, optimize=True)
            written.append(target)
    return written


def main() -> None:
    _require_captures()
    written = [build_github_hero(), build_mobile_composite()]
    written += build_gallery()
    for path in written:
        print(path.relative_to(ROOT))


if __name__ == "__main__":
    main()

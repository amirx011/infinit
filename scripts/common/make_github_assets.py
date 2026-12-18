#!/usr/bin/env python3
"""Build the English GitHub images from the captured app screens.

Input:  docs/store/captures/en-light/*.png
        docs/store/captures/en-dark/*.png
        docs/store/captures/en-extra/*.png
Output: docs/images/overview.png       (README hero)
        docs/images/mobile.png         (README light/dark phone pair)
        docs/images/github/*.png       (five phone and five desktop shots)

The two README images keep their existing composition. The gallery is eleven
standalone English shots, five at phone width and six at desktop width, no
caption, so each image can be dropped into a README, an issue or a release
note on its own.

The captures come from the same run as the Myket set:

    INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart

    python3 scripts/common/make_github_assets.py
"""

from __future__ import annotations

import pathlib

from PIL import Image, ImageDraw, ImageFilter

from make_store_assets import (
    ACCENT,
    APP,
    BLACK,
    CAPTURES,
    FONT_DISPLAY,
    GRID,
    PAPER,
    _rgb,
    font,
    grid_background,
    phone_panel,
    tilted,
)

ROOT = pathlib.Path(__file__).resolve().parents[2]
IMAGES = ROOT / "docs" / "images"
GALLERY = IMAGES / "github"

# Five phone shots and six desktop shots, in display order. The phone row
# covers the everyday flow; the desktop row shows the wide workbenches.
PHONE_SHOTS = [
    ("en-light", "01-home", "01-home-light"),
    ("en-light", "02-result", "02-result-light"),
    ("en-dark", "03-graph", "03-graph-dark"),
    ("en-light", "04-scan", "04-scan-light"),
    ("en-dark", "05-ink", "05-ink-dark"),
]
DESKTOP_SHOTS = [
    ("en-extra", "desktop-result-dark", "06-desktop-result-dark"),
    ("en-extra", "desktop-matrix-dark", "07-desktop-matrix-dark"),
    ("en-extra", "desktop-curve-dark", "08-desktop-curve-dark"),
    ("en-extra", "desktop-surface-dark", "09-desktop-surface-dark"),
    ("en-extra", "desktop-settings-dark", "10-desktop-settings-dark"),
    ("en-extra", "desktop-notebook-dark", "11-desktop-notebook-dark"),
]


def _require_captures() -> None:
    missing = [
        f"{folder}/{name}.png"
        for folder, name, _ in PHONE_SHOTS + DESKTOP_SHOTS
        if not (CAPTURES / folder / f"{name}.png").exists()
    ]
    missing += [
        f"en-extra/{name}.png"
        for name in ("matrix-answer-dark", "desktop-graph-dark")
        if not (CAPTURES / "en-extra" / f"{name}.png").exists()
    ]
    if missing:
        raise SystemExit(
            "English captures are missing: "
            + ", ".join(missing)
            + "\nRun INFINIT_CAPTURE=1 flutter test --no-pub "
            "test/store_screens_test.dart in app/ first."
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
        (198, 62), "infinit", font=font(FONT_DISPLAY, 32), fill="#E7ECF5"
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
    desktop = Image.open(CAPTURES / "en-extra" / "desktop-result-dark.png")
    canvas.alpha_composite(
        phone_panel(desktop, 1000, radius_ratio=0.02), (556, 110)
    )

    graph = Image.open(CAPTURES / "en-extra" / "desktop-graph-dark.png")
    gw, gh = graph.size
    plot = graph.crop(
        (round(gw * 0.08), round(gh * 0.36), round(gw * 0.90), round(gh * 0.90))
    )
    canvas.alpha_composite(phone_panel(plot, 430, radius_ratio=0.03), (62, 602))

    matrix = Image.open(CAPTURES / "en-extra" / "matrix-answer-dark.png")
    mw, mh = matrix.size
    answer = matrix.crop(
        (round(mw * 0.02), round(mh * 0.02), round(mw * 0.98), round(mh * 0.86))
    )
    phone = phone_panel(answer, 208, radius_ratio=0.04).rotate(
        4, resample=Image.BICUBIC, expand=True
    )
    canvas.alpha_composite(phone, (1408, 468))

    IMAGES.mkdir(parents=True, exist_ok=True)
    target = IMAGES / "overview.png"
    canvas.convert("RGB").save(target, optimize=True)
    return target


def build_mobile_composite() -> pathlib.Path:
    """One light and one dark phone, tilted, on the launcher's black paper."""
    size = (1600, 1000)
    canvas = grid_background(size, fill=BLACK, line="#15171F").convert("RGBA")
    light = Image.open(CAPTURES / "en-light" / "02-result.png")
    dark = Image.open(CAPTURES / "en-dark" / "02-result.png")
    left = tilted(light, 360, -7)
    right = tilted(dark, 360, 7)
    canvas.alpha_composite(left, (180, 70))
    canvas.alpha_composite(right, (870, 90))
    IMAGES.mkdir(parents=True, exist_ok=True)
    target = IMAGES / "mobile.png"
    canvas.convert("RGB").save(target, optimize=True)
    return target


def frame_shot(shot: Image.Image, *, dark: bool) -> Image.Image:
    """A single phone on the same graph paper as the README hero."""
    width = 560
    panel = phone_panel(shot, width)
    margin = 48
    canvas = grid_background(
        (panel.width + margin * 2, panel.height + margin * 2),
        fill=BLACK if dark else PAPER,
        line="#15171F" if dark else GRID,
    ).convert("RGBA")
    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        (
            margin - 6,
            margin + 18,
            margin + panel.width + 6,
            margin + panel.height + 30,
        ),
        radius=48,
        fill=(0, 0, 0, 110 if dark else 34),
    )
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(14)))
    canvas.alpha_composite(panel, (margin, margin))
    return canvas.convert("RGB")


def _brand_mark(height: int, color: str) -> Image.Image:
    """The infinity mark, resized and flat-tinted to an accent colour."""
    mark = Image.open(APP / "assets" / "branding" / "infinit-mark.png")
    mark = mark.convert("RGBA")
    width = round(height * mark.width / mark.height)
    mark = mark.resize((width, height), Image.LANCZOS)
    tint = Image.new("RGBA", mark.size, (*_rgb(color), 255))
    tint.putalpha(mark.getchannel("A"))
    return tint


def frame_desktop_shot(shot: Image.Image, *, dark: bool) -> Image.Image:
    """A desktop window with the brand mark tucked into the paper margin."""
    width = 1120
    height = round(width * shot.height / shot.width)
    margin = 56
    footer = 104
    size = (width + margin * 2, height + margin + footer)
    canvas = grid_background(
        size,
        fill=BLACK if dark else PAPER,
        line="#15171F" if dark else GRID,
    ).convert("RGBA")

    # A large mark bleeds off the bottom-right corner, faint enough to read as
    # a watermark on the paper rather than a second logo.
    ghost = _brand_mark(150, ACCENT)
    ghost.putalpha(ghost.getchannel("A").point(lambda v: v * 16 // 100))
    canvas.alpha_composite(ghost, (canvas.width - 220, canvas.height - 118))

    shadow = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).rounded_rectangle(
        (
            margin - 8,
            margin + 20,
            margin + width + 8,
            margin + height + 32,
        ),
        radius=24,
        fill=(0, 0, 0, 120 if dark else 36),
    )
    canvas.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(18)))

    screen = shot.convert("RGB").resize((width, height), Image.LANCZOS)
    mask = Image.new("L", screen.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, width - 1, height - 1), radius=16, fill=255
    )
    canvas.paste(screen, (margin, margin), mask)
    draw = ImageDraw.Draw(canvas)
    draw.rounded_rectangle(
        (margin, margin, margin + width, margin + height),
        radius=16,
        outline="#2A2E3A" if dark else "#D7DEEA",
        width=2,
    )

    # Signature strip: the mark and wordmark at the left, an accent rule that
    # runs to the right edge. It sits outside the screenshot, so no UI is faked.
    baseline = margin + height + 26
    draw.line(
        (margin, baseline, canvas.width - margin, baseline),
        fill="#1E2330" if dark else "#DCE3EF",
        width=1,
    )
    logo = _brand_mark(30, ACCENT)
    logo_top = baseline + 26
    canvas.alpha_composite(logo, (margin + 2, logo_top))
    draw.text(
        (margin + logo.width + 16, logo_top + 15),
        "infinit",
        font=font(FONT_DISPLAY, 23),
        anchor="lm",
        fill="#E7ECF5" if dark else "#1A1F2E",
    )
    draw.line(
        (margin + logo.width + 150, logo_top + 15, canvas.width - margin, logo_top + 15),
        fill=(*_rgb(ACCENT), 150) if dark else "#B9C4DA",
        width=1,
    )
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
            # Every en-extra capture in the test harness is dark.
            is_dark = folder.endswith("dark") or folder == "en-extra"
            target = GALLERY / f"{out}.png"
            framer(shot, dark=is_dark).save(target, optimize=True)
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

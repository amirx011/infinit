#!/usr/bin/env python3
"""Build the English GitHub images from the captured app screens.

Input:  docs/store/captures/en-light/*.png
        docs/store/captures/en-dark/*.png
        docs/store/captures/en-extra/*.png
        site/index.html (optional, for the study-library shot)
Output: docs/images/overview.png       (README hero)
        docs/images/mobile.png         (README light/dark phone pair)
        docs/images/github/*.png       (ten English screenshots)

The two README images keep their existing composition. The gallery is new:
one framed phone per file, dark or light, no caption, so each image can be
dropped into a README, an issue or a release note on its own.

The captures come from the same run as the Myket set:

    INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart

    python3 scripts/make_github_assets.py
"""

from __future__ import annotations

import pathlib
import shutil
import subprocess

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

ROOT = pathlib.Path(__file__).resolve().parents[1]
IMAGES = ROOT / "docs" / "images"
GALLERY = IMAGES / "github"
SITE = ROOT / "site" / "index.html"
SITE_CAPTURE = CAPTURES / "site" / "study-article.png"

# Ten gallery images, in display order. The study-library page comes from the
# site build, not the widget test, because it lives in a WebView.
GALLERY_SHOTS = [
    ("en-light", "01-home", "01-home-light"),
    ("en-light", "02-result", "02-result-light"),
    ("en-light", "03-graph", "03-graph-light"),
    ("en-light", "04-scan", "04-scan-light"),
    ("en-light", "05-ink", "05-ink-light"),
    ("en-dark", "06-matrix", "06-matrix-dark"),
    ("en-dark", "07-curve", "07-curve-dark"),
    ("en-dark", "08-surface", "08-surface-dark"),
    ("en-dark", "09-settings", "09-settings-dark"),
    ("en-dark", "10-about", "10-about-dark"),
    ("site", "study-article", "11-study-light"),
]


def _require_captures() -> None:
    missing = [
        f"{folder}/{name}.png"
        for folder, name, _ in GALLERY_SHOTS
        if folder != "site" and not (CAPTURES / folder / f"{name}.png").exists()
    ]
    missing += [
        f"en-extra/{name}.png"
        for name in (
            "desktop-result-dark",
            "desktop-graph-dark",
            "matrix-answer-dark",
        )
        if not (CAPTURES / "en-extra" / f"{name}.png").exists()
    ]
    if missing:
        raise SystemExit(
            "English captures are missing: "
            + ", ".join(missing)
            + "\nRun INFINIT_CAPTURE=1 flutter test --no-pub "
            "test/store_screens_test.dart in app/ first."
        )


def _chrome() -> str | None:
    for name in ("google-chrome", "google-chrome-stable", "chromium", "chromium-browser"):
        found = shutil.which(name)
        if found:
            return found
    return None


def capture_study_site() -> pathlib.Path | None:
    """Renders the offline library at phone size for the gallery."""
    chrome = _chrome()
    if chrome is None or not SITE.exists():
        print("study-site shot skipped: no Chrome or site/index.html")
        return None
    SITE_CAPTURE.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        [
            chrome,
            "--headless=new",
            "--disable-gpu",
            "--no-sandbox",
            "--hide-scrollbars",
            "--force-device-scale-factor=3",
            "--window-size=390,844",
            "--virtual-time-budget=5000",
            f"--screenshot={SITE_CAPTURE}",
            f"file://{SITE}#/article/derivative",
        ],
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    return SITE_CAPTURE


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


def build_gallery() -> list[pathlib.Path]:
    GALLERY.mkdir(parents=True, exist_ok=True)
    for stale in GALLERY.glob("*.png"):
        stale.unlink()
    study = capture_study_site()
    written: list[pathlib.Path] = []
    for folder, name, out in GALLERY_SHOTS:
        if folder == "site":
            if study is None:
                continue
            shot = Image.open(study)
            dark = False
        else:
            shot = Image.open(CAPTURES / folder / f"{name}.png")
            dark = folder.endswith("dark")
        target = GALLERY / f"{out}.png"
        frame_shot(shot, dark=dark).save(target, optimize=True)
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

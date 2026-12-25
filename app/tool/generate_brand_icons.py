#!/usr/bin/env python3
"""Regenerate the static app icons from the source mark.

The launcher icon is a fixed Android resource; changing the UI palette does not
recolor it.  This script refreshes the default adaptive/legacy launcher icons,
the splash logo, desktop branding files and the in-app mark.

Run from the app directory:

    python3 tool/generate_brand_icons.py
"""

from __future__ import annotations

import pathlib

from PIL import Image, ImageDraw

APP = pathlib.Path(__file__).resolve().parents[1]
RES = APP / "android" / "app" / "src" / "main" / "res"
BRANDING = APP / "assets" / "branding"

MARK_ACCENT = "#4F8DF7"
MARK_MONOCHROME = "#FFFFFF"

DENSITIES = {
    "mdpi": 48,
    "hdpi": 72,
    "xhdpi": 96,
    "xxhdpi": 144,
    "xxxhdpi": 192,
}


def hex_rgb(value: str) -> tuple[int, int, int]:
    value = value.lstrip("#")
    return tuple(int(value[i : i + 2], 16) for i in (0, 2, 4))


def recolor(source: Image.Image, accent: str) -> Image.Image:
    """Tint the mark with one flat colour, keeping its alpha."""
    tint = Image.new("RGBA", source.size, (*hex_rgb(accent), 255))
    tint.putalpha(source.getchannel("A"))
    return tint


def adaptive_foreground(source_mark: Image.Image) -> Image.Image:
    """Place the mark inside the 108dp adaptive safe zone at xxxhdpi."""
    side = round(192 * 2.25)  # xxxhdpi legacy 192 -> 108dp adaptive tile
    canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    icon = source_mark.copy()
    icon.thumbnail((int(side * 0.62), int(side * 0.62)), Image.LANCZOS)
    canvas.alpha_composite(icon, ((side - icon.width) // 2, (side - icon.height) // 2))
    return canvas


BLACK = "#000000"
GRID = "#15171F"
AXIS = "#2A2E3A"


def background(size: int, round_icon: bool) -> Image.Image:
    """Black graph-paper tile, clipped to the legacy launcher shape.

    The grid is deliberately one step above black: it says "math workbench"
    at 128 px and up, and disappears into the black at 16-48 px instead of
    turning into noise.
    """
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    fill = Image.new("RGBA", (size, size), (*hex_rgb(BLACK), 255))
    grid = ImageDraw.Draw(fill)
    step = size / 8
    width = max(1, round(size / 256))
    for i in range(1, 8):
        at = round(i * step)
        grid.line((at, 0, at, size), fill=(*hex_rgb(GRID), 255), width=width)
        grid.line((0, at, size, at), fill=(*hex_rgb(GRID), 255), width=width)

    # The two centre lines are the axes of the plotted mark, one shade
    # brighter than the grid so the tile reads as a coordinate plane rather
    # than wallpaper.
    mid = size // 2
    axis_width = max(1, round(size / 128))
    grid.line((mid, 0, mid, size), fill=(*hex_rgb(AXIS), 255), width=axis_width)
    grid.line((0, mid, size, mid), fill=(*hex_rgb(AXIS), 255), width=axis_width)

    mask = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(mask)
    if round_icon:
        draw.ellipse((0, 0, size - 1, size - 1), fill=255)
    else:
        radius = round(size * 0.22)
        draw.rounded_rectangle((0, 0, size - 1, size - 1), radius=radius, fill=255)
    img.paste(fill, (0, 0), mask)
    return img


def legacy_icon(foreground: Image.Image, size: int, round_icon: bool) -> Image.Image:
    base = background(size, round_icon)
    mark = foreground.resize((size, size), Image.LANCZOS)
    base.alpha_composite(mark)
    return base


# Android masks the adaptive icon itself, so its foreground already sits inside
# a safe zone.  Desktop launchers draw the tile as-is, which left the mark at a
# little over half the width of the icon; desktop builds use a larger one.
DESKTOP_MARK_SCALE = 1.55

DESKTOP_SIZES = (16, 24, 32, 48, 64, 96, 128, 192, 256, 512, 1024)

ICO_SIZES = ((16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256))


def desktop_icon(foreground: Image.Image, size: int) -> Image.Image:
    base = background(size, False)
    inner = round(size * DESKTOP_MARK_SCALE)
    mark = foreground.resize((inner, inner), Image.LANCZOS)
    pad = (inner - size) // 2
    if pad > 0:
        mark = mark.crop((pad, pad, pad + size, pad + size))
    base.alpha_composite(mark)
    return base


def main() -> None:
    source_mark = Image.open(BRANDING / "infinit-mark.png").convert("RGBA")
    source_foreground = adaptive_foreground(source_mark)

    # An adaptive foreground is 108dp square, so it is 2.25x the legacy size.
    def foreground_size(legacy: int) -> int:
        return round(legacy * 2.25)

    default_fg = recolor(source_foreground, MARK_ACCENT)
    default_mono = recolor(source_foreground, MARK_MONOCHROME)
    for density, size in DENSITIES.items():
        target = (foreground_size(size), foreground_size(size))
        fg = default_fg if default_fg.size == target else default_fg.resize(
            target, Image.LANCZOS
        )
        mono = default_mono if default_mono.size == target else default_mono.resize(
            target, Image.LANCZOS
        )
        fg.save(RES / f"drawable-{density}" / "ic_launcher_foreground.png")
        mono.save(RES / f"drawable-{density}" / "ic_launcher_monochrome.png")
        legacy_icon(default_fg, size, False).save(RES / f"mipmap-{density}" / "ic_launcher.png")
        legacy_icon(default_fg, size, True).save(RES / f"mipmap-{density}" / "ic_launcher_round.png")

    # The splash logo and the Linux/window icon use the same brand mark.
    legacy_icon(default_fg, 512, False).save(RES / "drawable-nodpi" / "launch_logo.png")
    for size in DESKTOP_SIZES:
        icon = desktop_icon(default_fg, size)
        icon.save(BRANDING / f"infinit-icon-{size}.png")
        if size == 1024:
            icon.save(
                APP / "windows" / "runner" / "resources" / "app_icon.ico",
                format="ICO",
                sizes=ICO_SIZES,
            )
            icon.save(BRANDING / "infinit-icon.ico", format="ICO", sizes=ICO_SIZES)

    # The in-app mark is used as an alpha mask (ShaderMask srcIn), so keep its
    # shape and only refresh the colour for non-masked uses.
    recolor(source_mark, MARK_ACCENT).save(BRANDING / "infinit-mark.png")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Regenerate the app icons from the source mark.

The launcher icon is a static Android resource, so a palette change at runtime
cannot recolor it in place.  This script pre-renders one adaptive/legacy icon
per accent palette; the Android side switches between them with activity
aliases (see MainActivity.set_launcher_icon).

Run from the app directory:

    python3 tool/generate_brand_icons.py
"""

from __future__ import annotations

import pathlib

from PIL import Image, ImageDraw

APP = pathlib.Path(__file__).resolve().parents[1]
RES = APP / "android" / "app" / "src" / "main" / "res"
BRANDING = APP / "assets" / "branding"

# Foreground mark colours taken from OdePalette in lib/src/theme.dart.
PALETTES = {
    "ocean": ("#5CC8FF", "#5EEAD4"),
    "indigo": ("#4F8DF7", "#8B8CF9"),
    "emerald": ("#34D399", "#2DD4BF"),
    "amber": ("#FBBF24", "#FB923C"),
    "rose": ("#FB7185", "#F0ABFC"),
    "graphite": ("#A8B6CC", "#7DD3FC"),
}
DEFAULT = "indigo"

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


def lerp(a: tuple[int, int, int], b: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def mark_bbox(image: Image.Image) -> tuple[int, int, int, int]:
    alpha = image.getchannel("A")
    return alpha.getbbox() or (0, 0, image.width, image.height)


def recolor(source: Image.Image, accent: str, alt: str) -> Image.Image:
    """Tint the white mark flat with the palette accent, keeping its alpha."""
    tint = Image.new("RGBA", source.size, (*hex_rgb(accent), 255))
    tint.putalpha(source.getchannel("A"))
    return tint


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
    source_foreground = Image.open(RES / "drawable-xxxhdpi" / "ic_launcher_foreground.png").convert("RGBA")
    monochrome = Image.open(RES / "drawable-xxxhdpi" / "ic_launcher_monochrome.png").convert("RGBA")

    # An adaptive foreground is 108dp square, so it is 2.25x the legacy size.
    def foreground_size(legacy: int) -> int:
        return round(legacy * 2.25)

    # Per-density foregrounds for every palette.
    for density, size in DENSITIES.items():
        src_path = RES / f"drawable-{density}" / "ic_launcher_foreground.png"
        src = Image.open(src_path).convert("RGBA")
        target = (foreground_size(size), foreground_size(size))
        if src.size != target:
            src = src.resize(target, Image.LANCZOS)
        for palette, (accent, alt) in PALETTES.items():
            recolor(src, accent, alt).save(
                RES / f"drawable-{density}" / f"ic_launcher_foreground_{palette}.png"
            )

    # Adaptive icon XML per palette.
    for palette in PALETTES:
        for suffix in ("", "_round"):
            name = f"ic_launcher_{palette}{suffix}"
            xml = f"""<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@drawable/ic_launcher_background" />
    <foreground android:drawable="@drawable/ic_launcher_foreground_{palette}" />
    <monochrome android:drawable="@drawable/ic_launcher_monochrome" />
</adaptive-icon>
"""
            (RES / "mipmap-anydpi-v26" / f"{name}.xml").write_text(xml)

    # Legacy mipmaps per palette.
    for density, size in DENSITIES.items():
        for palette, (accent, alt) in PALETTES.items():
            foreground = recolor(source_foreground, accent, alt)
            legacy_icon(foreground, size, False).save(
                RES / f"mipmap-{density}" / f"ic_launcher_{palette}.png"
            )
            legacy_icon(foreground, size, True).save(
                RES / f"mipmap-{density}" / f"ic_launcher_{palette}_round.png"
            )

    # Make the default palette the packaged icon everywhere.
    default_fg = recolor(source_foreground, *PALETTES[DEFAULT])
    for density, size in DENSITIES.items():
        target = (foreground_size(size), foreground_size(size))
        fg = default_fg if default_fg.size == target else default_fg.resize(
            target, Image.LANCZOS
        )
        fg.save(RES / f"drawable-{density}" / "ic_launcher_foreground.png")
        legacy_icon(default_fg, size, False).save(RES / f"mipmap-{density}" / "ic_launcher.png")
        legacy_icon(default_fg, size, True).save(RES / f"mipmap-{density}" / "ic_launcher_round.png")
    monochrome.save(RES / "drawable-xxxhdpi" / "ic_launcher_monochrome.png")

    # The splash logo and the Linux/window icon follow the default palette.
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
    source_mark = Image.open(BRANDING / "infinit-mark.png").convert("RGBA")
    recolor(source_mark, *PALETTES[DEFAULT]).save(BRANDING / "infinit-mark.png")


if __name__ == "__main__":
    main()

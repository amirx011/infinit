#!/usr/bin/env python3
"""Build the Infinit Lab brand kit from one geometric construction.

The mark is a lemniscate of Bernoulli drawn as a constant-width ribbon.  The
RIB (the crossing) carries a single node, cut out of the ribbon so the mark
still reads in one colour and at 16 px.  Everything below is derived from the
same path, so the icon, the lockup and the contact sheet can never disagree.

    python3 tool/build_brand.py            # mark + lockups + contact sheet
    python3 tool/build_brand.py --concepts # also render the three concepts

Rendering needs librsvg (ImageMagick's RSVG delegate) and fontTools; both are
build-time tools, never shipped to the app.
"""

from __future__ import annotations

import math
import pathlib
import subprocess
import sys

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

APP = pathlib.Path(__file__).resolve().parents[1]
ROOT = APP.parent
BRAND = ROOT / "docs" / "brand"
LOGO = BRAND / "logo"
APP_BRANDING = APP / "assets" / "branding"
FONT = APP / "assets" / "fonts" / "SpaceGrotesk.ttf"

INK = "#0F1B33"
BLACK = "#000000"
GRID = "#15171F"
AXIS = "#2A2E3A"
PAPER = "#F5F7FB"
ACCENT = "#4455F2"
ACCENT_ALT = "#8B8CF9"

MARK_BOX = (0, 0, 1024, 512)


def lemniscate(count: int = 900) -> list[tuple[float, float]]:
    """Points of the lemniscate of Bernoulli, normalised to the mark box."""
    pts: list[tuple[float, float]] = []
    for i in range(count + 1):
        t = 2 * math.pi * i / count
        denom = 1 + math.sin(t) ** 2
        x = math.cos(t) / denom
        y = math.sin(t) * math.cos(t) / denom
        # The affine y-stretch keeps the curve geometric but gives the ribbon
        # the proportion an infinity sign needs at small sizes.
        pts.append((512 + 430 * x, 256 + 580 * y))
    return pts


def polyline(points: list[tuple[float, float]]) -> str:
    head = f"M {points[0][0]:.1f} {points[0][1]:.1f}"
    rest = " ".join(f"L {x:.1f} {y:.1f}" for x, y in points[1:])
    return f"{head} {rest}"


def _ribbon_svg(body: str, colour: str, width: float = 96) -> str:
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="512" viewBox="0 0 1024 512">
  <g fill="none" stroke="{colour}" stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round">
{body}
  </g>
</svg>
"""


def concept_a() -> str:
    """A — one continuous ribbon with a node cut out at the crossing."""
    body = f"""    <path d="{polyline(lemniscate())}"/>
    <path d="{polyline(lemniscate())}" stroke="none"/>
    <circle cx="512" cy="256" r="34" fill="{ACCENT}" stroke="none"/>
    <circle cx="512" cy="256" r="78" fill="none" stroke="none"/>"""
    # The ring gap is cut with a mask so the dot and the ribbon stay one path
    # in the monochrome build.
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="512" viewBox="0 0 1024 512">
  <defs>
    <mask id="node">
      <rect width="1024" height="512" fill="black"/>
      <path d="{polyline(lemniscate())}" fill="none" stroke="white" stroke-width="96"
            stroke-linecap="round" stroke-linejoin="round"/>
      <circle cx="512" cy="256" r="78" fill="black"/>
      <circle cx="512" cy="256" r="34" fill="white"/>
    </mask>
  </defs>
  <g mask="url(#node)">
    <rect width="1024" height="512" fill="{ACCENT}"/>
  </g>
</svg>
"""


def concept_a_simple() -> str:
    """A for the monochrome/white builds: ribbon, gap ring and node, one ink."""
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="512" viewBox="0 0 1024 512">
  <defs>
    <mask id="node">
      <rect width="1024" height="512" fill="black"/>
      <path d="{polyline(lemniscate())}" fill="none" stroke="white" stroke-width="96"
            stroke-linecap="round" stroke-linejoin="round"/>
      <circle cx="512" cy="256" r="78" fill="black"/>
      <circle cx="512" cy="256" r="34" fill="white"/>
    </mask>
  </defs>
  <rect width="1024" height="512" fill="{INK}" mask="url(#node)"/>
</svg>
"""


def concept_b() -> str:
    """B — the same graph drawn as two open arcs that nearly meet."""
    pts = lemniscate()
    half = len(pts) // 2
    gap = 26
    left = pts[gap : half - gap]
    right = pts[half + gap : -gap]
    body = f"""    <path d="{polyline(left)}"/>
    <path d="{polyline(right)}"/>"""
    return _ribbon_svg(body, INK)


def concept_c() -> str:
    """C — a monogram: the ribbon plus the 'i' node floating above the rib."""
    body = f"""    <path d="{polyline(lemniscate())}"/>"""
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="512" viewBox="0 0 1024 512">
  <g fill="none" stroke="{INK}" stroke-width="96" stroke-linecap="round" stroke-linejoin="round">
{body}
  </g>
  <circle cx="512" cy="70" r="38" fill="{INK}"/>
</svg>
"""


def wordmark(text: str = "Infinit Lab", size: int = 100) -> str:
    """The wordmark as real outlines from the bundled Space Grotesk."""
    font = TTFont(FONT)
    glyphs = font.getGlyphSet()
    cmap = font.getBestCmap()
    upem = font["head"].unitsPerEm
    scale = size / upem
    pen = SVGPathPen(glyphs)
    x = 0.0
    parts: list[str] = []
    previous = None
    hmtx = font["hmtx"]
    kern = {}
    try:
        for table in font["kern"].kernTables:
            kern.update(table.kernTable)
    except KeyError:
        pass
    for char in text:
        name = cmap[ord(char)]
        pair = (kern.get((previous, name)) or 0) if previous else 0
        x += pair * scale
        glyph = glyphs[name]
        pen = SVGPathPen(glyphs)
        glyph.draw(pen)
        parts.append(
            f'<path transform="translate({x:.2f} 0) scale({scale:.6f} {-scale:.6f})" d="{pen.getCommands()}"/>'
        )
        x += hmtx[name][0] * scale
        previous = name
    width = x
    return "\n".join(parts), width


def svg_document(width: int, height: int, body: str) -> str:
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}">\n{body}\n</svg>\n'
    )


def render(svg_path: pathlib.Path, png_path: pathlib.Path, width: int | None = None) -> None:
    png_path.parent.mkdir(parents=True, exist_ok=True)
    args = ["magick", "-background", "none", str(svg_path)]
    if width:
        args += ["-resize", f"{width}x"]
    args.append(str(png_path))
    subprocess.run(args, check=True)


def write(path: pathlib.Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def build_mark() -> None:
    """The shipped mark: white on transparent, tinted at runtime."""
    write(LOGO / "mark.svg", concept_a_simple())
    write(LOGO / "mark-white.svg", concept_a_simple())
    write(LOGO / "mark-ink.svg", concept_a_simple())
    write(LOGO / "mark-accent.svg", concept_a())
    # One-colour mark: the node and ribbon share ink, the gap does the work.
    write(LOGO / "mark-monochrome.svg", concept_a_simple())

    render(LOGO / "mark.svg", APP_BRANDING / "infinit-mark.png", width=2048)
    # Keep the white source for the icon generator.
    render(LOGO / "mark-white.svg", BRAND / "_mark-white.png", width=2048)


def _mark_inner(ink: str) -> str:
    """The mark's SVG body with every ink fill swapped for the lockup colour."""
    svg = (LOGO / "mark.svg").read_text(encoding="utf-8")
    return svg.split(">", 1)[1].rsplit("</svg>", 1)[0].replace(INK, ink)


def _lockup_body(mark_ink: str, text_ink: str, mark_w: int, mark_h: int, gap: int, x: int, baseline: int) -> str:
    paths, _ = wordmark(size=126)
    return f"""  <svg x="{x}" y="0" width="{mark_w}" height="{mark_h}" viewBox="0 0 1024 512" preserveAspectRatio="xMinYMid meet">
{_mark_inner(mark_ink)}
  </svg>
  <g transform="translate({x + mark_w + gap} {baseline})" fill="{text_ink}">
{paths}
  </g>"""


def build_lockups() -> None:
    paths, word_width = wordmark(size=126)
    gap = 64
    mark_w, mark_h = 440, 220
    width = int(mark_w + gap + word_width)
    height = 300
    baseline = 200

    body = _lockup_body(INK, INK, mark_w, mark_h, gap, 0, baseline)
    write(LOGO / "lockup-horizontal.svg", svg_document(width, height, body))

    body_white = _lockup_body(PAPER, PAPER, mark_w, mark_h, gap, 0, baseline)
    write(LOGO / "lockup-horizontal-white.svg", svg_document(width, height, body_white))

    # Stacked lockup: mark above the wordmark, centred.
    stacked_w = max(int(mark_w), int(word_width))
    stacked_h = int(mark_h + 96 + 150)
    sx = (stacked_w - mark_w) / 2
    wx = (stacked_w - word_width) / 2
    body = f"""  <svg x="{sx}" y="0" width="{mark_w}" height="{mark_h}" viewBox="0 0 1024 512" preserveAspectRatio="xMidYMid meet">
{_mark_inner(INK)}
  </svg>
  <g transform="translate({wx} {mark_h + 96 + 110})" fill="{INK}">
{paths}
  </g>"""
    write(LOGO / "lockup-stacked.svg", svg_document(stacked_w, stacked_h, body))

    render(LOGO / "lockup-horizontal.svg", LOGO / "lockup-horizontal.png", width=1600)
    render(LOGO / "lockup-horizontal-white.svg", LOGO / "lockup-horizontal-white.png", width=1600)
    render(LOGO / "lockup-stacked.svg", LOGO / "lockup-stacked.png", width=1000)


def build_android_sources() -> None:
    """White adaptive foreground and monochrome layer, mark inside the safe zone."""
    mark = Image.open(APP_BRANDING / "infinit-mark.png").convert("RGBA")
    res = APP / "android" / "app" / "src" / "main" / "res"
    side = round(192 * 2.25)  # xxxhdpi legacy 192 -> 108dp adaptive tile
    canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    icon = mark.copy()
    icon.thumbnail((int(side * 0.62), int(side * 0.62)), Image.LANCZOS)
    canvas.alpha_composite(icon, ((side - icon.width) // 2, (side - icon.height) // 2))
    canvas.save(res / "drawable-xxxhdpi" / "ic_launcher_foreground.png")
    canvas.save(res / "drawable-xxxhdpi" / "ic_launcher_monochrome.png")


def grid_tile(size: int) -> Image.Image:
    """The launcher tile: black graph paper with the axes one shade brighter."""
    tile = Image.new("RGBA", (size, size), BLACK)
    draw = ImageDraw.Draw(tile)
    step = size / 8
    width = max(1, round(size / 256))
    for i in range(1, 8):
        at = round(i * step)
        draw.line((at, 0, at, size), fill=GRID, width=width)
        draw.line((0, at, size, at), fill=GRID, width=width)
    mid = size // 2
    axis = max(1, round(size / 128))
    draw.line((mid, 0, mid, size), fill=AXIS, width=axis)
    draw.line((0, mid, size, mid), fill=AXIS, width=axis)
    return tile


def build_contact_sheet() -> None:
    """Sizes, colours and Android masks on one page."""
    sheet = Image.new("RGB", (1600, 1320), PAPER)
    draw = ImageDraw.Draw(sheet)
    title = ImageFont.truetype(str(FONT), 40)
    label = ImageFont.truetype(str(FONT), 22)
    draw.text((60, 40), "Infinit Lab — mark contact sheet", font=title, fill=INK)

    mark = Image.open(APP_BRANDING / "infinit-mark.png").convert("RGBA")
    white = Image.open(BRAND / "_mark-white.png").convert("RGBA")

    def tinted(source: Image.Image, colour: str) -> Image.Image:
        flat = Image.new("RGBA", source.size, colour)
        flat.putalpha(source.getchannel("A"))
        return flat

    indigo = tinted(mark, ACCENT)
    paper_mark = tinted(mark, PAPER)
    ink_mark = tinted(mark, INK)

    y = 120
    for name, image in (("accent", indigo), ("ink", ink_mark)):
        x = 60
        draw.text((x, y - 34), name, font=label, fill=INK)
        for size in (16, 24, 32, 48, 64, 96, 128):
            icon = image.copy()
            icon.thumbnail((size, size), Image.LANCZOS)
            sheet.paste(icon, (x, y + (128 - icon.height) // 2), icon)
            x += size + 36
        y += 180

    # Black tile with the paper mark, at the sizes Android asks for.
    draw.text((60, y - 34), "on black", font=label, fill=INK)
    x = 60
    for size in (48, 72, 96, 144, 192):
        tile = grid_tile(size)
        icon = paper_mark.copy()
        icon.thumbnail((int(size * 0.62), int(size * 0.62)), Image.LANCZOS)
        tile.alpha_composite(icon, ((size - icon.width) // 2, (size - icon.height) // 2))
        sheet.paste(tile, (x, y + (192 - size) // 2), tile)
        x += size + 40

    # Masks: circle, squircle and rounded square, as Android applies them.
    y += 300
    draw.text((60, y - 34), "Android masks", font=label, fill=INK)
    x = 60
    for radius_kind in ("circle", "squircle", "rounded"):
        size = 220
        tile = grid_tile(size)
        icon = paper_mark.copy()
        icon.thumbnail((int(size * 0.58), int(size * 0.58)), Image.LANCZOS)
        tile.alpha_composite(icon, ((size - icon.width) // 2, (size - icon.height) // 2))
        mask = Image.new("L", (size, size), 0)
        md = ImageDraw.Draw(mask)
        if radius_kind == "circle":
            md.ellipse((0, 0, size - 1, size - 1), fill=255)
        elif radius_kind == "squircle":
            md.rounded_rectangle((0, 0, size - 1, size - 1), radius=size // 3, fill=255)
        else:
            md.rounded_rectangle((0, 0, size - 1, size - 1), radius=size // 6, fill=255)
        sheet.paste(tile, (x, y), mask)
        x += size + 36

    # The lockup on paper and on ink.
    lock = Image.open(LOGO / "lockup-horizontal.png").convert("RGBA")
    lock.thumbnail((700, 200), Image.LANCZOS)
    sheet.paste(lock, (60, 1090), lock)
    # The lockup strip stays plain: the grid belongs to the icon tile.
    dark = Image.new("RGBA", (720, 180), BLACK)
    lock_white = Image.open(LOGO / "lockup-horizontal-white.png").convert("RGBA")
    lock_white.thumbnail((680, 160), Image.LANCZOS)
    dark.alpha_composite(lock_white, (20, (180 - lock_white.height) // 2))
    sheet.paste(dark, (820, 1100), dark)

    BRAND.mkdir(parents=True, exist_ok=True)
    sheet.save(BRAND / "contact-sheet.png")


def build_app_icon_svg() -> None:
    """The scalable Linux/app icon: black graph-paper tile plus the white mark."""
    step = 1024 / 8
    vertical = " ".join(f"M {round(i * step)},0 V 1024" for i in range(1, 8))
    horizontal = " ".join(f"M 0,{round(i * step)} H 1024" for i in range(1, 8))
    axes = "M 512,0 V 1024 M 0,512 H 1024"
    inner = _mark_inner("#FFFFFF")
    svg = f"""<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">
  <defs>
    <clipPath id="tile">
      <rect width="1024" height="1024" rx="225"/>
    </clipPath>
  </defs>
  <g clip-path="url(#tile)">
    <rect width="1024" height="1024" fill="{BLACK}"/>
    <path d="{vertical} {horizontal}" fill="none" stroke="{GRID}" stroke-width="4"/>
    <path d="{axes}" fill="none" stroke="{AXIS}" stroke-width="6"/>
    <svg x="32" y="272" width="960" height="480" viewBox="0 0 1024 512" preserveAspectRatio="xMidYMid meet">
{inner}
    </svg>
  </g>
</svg>
"""
    write(APP / "assets" / "branding" / "infinit-icon.svg", svg)


def build_concepts() -> None:
    for name, svg in (
        ("concept-a-ribbon.svg", concept_a()),
        ("concept-b-arcs.svg", concept_b()),
        ("concept-c-monogram.svg", concept_c()),
    ):
        write(BRAND / "concepts" / name, svg)
        render(BRAND / "concepts" / name, BRAND / "concepts" / name.replace(".svg", ".png"), width=900)


def main() -> None:
    build_concepts()
    build_mark()
    build_app_icon_svg()
    build_android_sources()
    build_lockups()
    build_contact_sheet()
    print("brand kit:", BRAND)


if __name__ == "__main__":
    sys.exit(main())

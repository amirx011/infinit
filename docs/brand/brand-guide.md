# Infinit Lab brand guide

The kit is generated, not hand-drawn: everything below comes from
`app/tool/build_brand.py`, so the icon, lockup, contact sheet and the in-app
mark cannot drift apart.

```sh
cd app
python3 tool/build_brand.py              # mark, lockups, contact sheet
python3 tool/build_brand.py --concepts   # the three concept boards
python3 tool/generate_brand_icons.py     # Android, Linux, Windows, web icons
```

Requirements: Python 3 with Pillow and fontTools, and librsvg (ImageMagick's
RSVG delegate). These are build-time tools and are not shipped.

## The mark

A lemniscate of Bernoulli drawn as a constant-width ribbon. The crossing (the
rib) carries one node; the node is a hole cut out of the ribbon rather than a
second colour, so the mark survives:

- one-colour printing,
- a 16 px launcher or favicon,
- Android's monochrome icon,
- a flat tint with the active palette (`BlendMode.srcIn` in `brand.dart`).

Aspect ratio is fixed at **1024 × 512** (2:1). The mark always sits on a flat
background; it has no gradient, glow, bevel or shadow.

The mark is read as a plotted curve: the lemniscate passes through the origin
of the tile, and the node marks the point where it crosses. The app tile is
**graph paper** — black, an 8 × 8 grid one step above black, and the two axes a
shade brighter than the grid. At 48 px and below the grid fades into the black
and only the ribbon and its node remain, so the icon still reads on a home
screen.

## Colour

| Token | Value | Use |
| --- | --- | --- |
| Ink | `#0F1B33` | Mark on light surfaces; app text |
| Paper | `#F5F7FB` | Mark on dark surfaces, lockup background |
| Accent | `#4455F2` | Node in the accent mark, links, focus |
| Accent alt | `#8B8CF9` | Secondary accent in the accent lockup |
| Tile | `#000000` | Launcher icon background |
| Grid | `#15171F` | Graph-paper grid on the tile |
| Axis | `#2A2E3A` | Tile axes through the mark's crossing |

The in-app mark is not hard-coded to these values: it is tinted with the
reader's active palette (indigo, emerald, ocean, amber, rose, graphite), which
is why the shipped asset is white-on-transparent.

## Files

| Path | What it is |
| --- | --- |
| `docs/brand/logo/mark.svg` | primary mark, ink on paper |
| `docs/brand/logo/mark-ink.svg` | ink-only cut, for light backgrounds |
| `docs/brand/logo/mark-accent.svg` | node in accent |
| `docs/brand/logo/mark-monochrome.svg` | one-colour, for monochrome slots |
| `docs/brand/logo/mark-white.svg` | white cut, for dark backgrounds |
| `docs/brand/logo/lockup-horizontal.*` | mark + "Infinit Lab" on one line |
| `docs/brand/logo/lockup-stacked.*` | mark above the name |
| `docs/brand/contact-sheet.png` | every cut at 16–512 px |
| `docs/brand/concepts/` | the three concepts that were compared |
| `app/assets/branding/infinit-*.png` | 16–1024 px in-app / store sources |
| `app/android/.../ic_launcher_*` | adaptive foregrounds per palette, flat background, monochrome |
| `app/windows/runner/resources/app_icon.ico` | Windows icon |
| `docs/images/` | Linux `.desktop` / AppImage / RPM sources where present |

## Clear space and minimum size

- Clear space: at least the height of the node on every side.
- On the tile, the mark spans the middle 62 % of the width (adaptive safe
  zone); do not enlarge it, the grid needs the margin to read.
- Minimum size: **16 px** for the mark alone; below that use the monochrome
  cut. The lockup needs **96 px** of width.
- Do not stretch, outline, rotate, or place the mark on a busy photo.

## Type

The name is set in Space Grotesk Bold (bundled, OFL). UI text is Vazirmatn
(bundled, OFL) for both Latin and Persian, so Persian and English share one
rhythm. The lockups are drawn by the script with Space Grotesk; do not retype
them in another face.

## Voice

Short, concrete, honest. Say what a screen does and what the engine did; do not
promise accuracy the scanner does not have (printed formulas are reliable,
handwriting is not). Persian copy follows the balanced semi-colloquial register
used across the app; no ALL-CAPS tracked labels and no `A · B · C` meta chains.

## Don'ts

- No gradient or glow on the mark.
- No drop shadow under the lockup.
- No second accent colour inside one lockup.
- No recolouring the ink cut; use `mark-white` on dark surfaces instead.
- No manufacturer artwork in store mockups.

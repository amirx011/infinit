# Phase 1 report — design system and brand

Status: **partially done.** The brand half is complete; the token/component
half already existed in `theme.dart` and `widgets.dart` and was reused rather
than rewritten.

## Done

- Chose and built the new mark (concept A) from one geometry:
  `app/tool/build_brand.py` renders the mark, ink/accent/white/monochrome cuts,
  horizontal and stacked lockups, the concept board and the contact sheet into
  `docs/brand/`.
- Regenerated every shipped icon from the same source:
  `app/assets/branding/infinit-16…1024.png`, Android adaptive foregrounds for
  all six palettes, monochrome icon, round icons, splash logo, Windows `.ico`.
- Flattened the Android adaptive background to `#0F1B33` and removed the
  gradient from the foreground generator (`app/tool/generate_brand_icons.py`).
- `InfinitMark` moved to `app/lib/src/shared/ui/brand.dart`, fixed at the 1024 × 512
  aspect ratio, tinted flat with the active palette.
- Header uses the mark on the Lab and nowhere else; the old decorative hero mark
  and the `_SideNav` duplicate were deleted.
- Reused the existing `OdePalette`, `OdeRadius`, `OdeSpace`, `OdeMotion` tokens;
  no new parallel token system was introduced.

## Not done (and not claimed)

- The debug Design Gallery screen from the plan was not built.
- No separate contrast table document was produced in this pass; contrast is
  enforced by the existing theme tests and the golden matrix, not by a new
  measured table.
- Brand guide and brand decisions: `docs/brand/brand-guide.md`,
  `docs/brand/decisions.md`.

## Verification

- `flutter analyze --no-pub` → no issues.
- `flutter test --no-pub` → 475 passing.
- Contact sheet checked by eye at 16/24/32/48 px; the node stays visible at 16.

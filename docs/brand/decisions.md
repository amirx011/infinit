# Brand decisions

## B-001 — Concept A (ribbon + node) is the identity

Three concepts were drawn from the same brief and rendered side by side in
`docs/brand/concepts/`:

- **A — ribbon + node.** A lemniscate of Bernoulli as a constant-width ribbon,
  with the crossing cut out and a node in the hole.
- **B — two arcs.** Two crescents that meet at the centre.
- **C — monogram.** An "∞" built from the letters L and I.

A was chosen. It is the only one that still reads as infinity when the node is
the only detail visible at 16 px, and the node gives the mark a single focal
point without a second colour. B collapses into two commas at small sizes, and C
reads as a company logotype first and a maths app second.

## B-002 — Flat only

No gradient, glow, bevel or shadow. The launcher foreground used to carry a
gradient treatment; it was flattened and the adaptive background is a single
`#0F1B33`. Reason: the plan's rule is that the mark must work in one colour,
and gradients make the small sizes muddy on low-DPI Android launchers.

## B-003 — One geometry, many cuts

The in-app mark, adaptive icon foreground, monochrome icon, Windows `.ico`,
store icon and all lockups are generated from the same path in
`app/tool/build_brand.py`. Editing an SVG by hand is not supported; re-run the
script instead.

## B-004 — The in-app mark is a tinted white cut

`InfinitMark` loads one white-on-transparent asset and tints it with the active
palette (`BlendMode.srcIn`). This keeps a single asset for six palettes and
guarantees the header mark always matches the accent.

## B-005 — Persian first in the store

Myket is the primary store for this audience, so the Persian (RTL) store set is
the primary one and English is secondary. This does not change the app's
default language (English) or its Persian completeness (both catalogues are
complete).

## B-006 — The tile is graph paper, black, with axes

The launcher tile used to be flat ink (`#0F1B33`). It is now black with an
8 × 8 grid (`#15171F`) and two axes (`#2A2E3A`) through the centre, so the tile
reads as the workbench the app is: a coordinate plane with a curve plotted on
it. The mark's crossing node sits exactly on the origin. The grid fades into
black below ~64 px, so small launchers stay clean rather than noisy.

Rejected: keeping flat ink (correct but generic) and adding ticks, labels or a
formula to the tile (unreadable at launcher sizes, and the icon is not a
screenshot).

## B-007 — No logo in the drawer header

The drawer starts with the destination list; the brand lives in the Lab header.
Repeating the lockup in the drawer added a third place for the old wordmark to
survive.

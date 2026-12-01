# Phase 4 — Workbenches

**Scope:** plan §5.6–5.10 and phase 4 of §12. Catalog/search/grouping already
shipped in phases 1–2; this phase finishes the shared workbench shell and the
matrix editor. No engine or JSON changes.

## One workbench shell, every solver page

Every page that renders a `ResultView` now goes through `TwoPaneWorkbench`:

| Area | Pages |
|---|---|
| Differential equations | `ode_page` |
| Calculus | `derivative_page`, `integral_page`, `limit_page`, `series_page`, `taylor_page`, `partial_page`, `optimize_page`, `tangent_page`, `behaviour_page`, `continuity_page` |
| Applications | `integral_apps_page`, `related_rates_page` |
| Geometry | `wronskian_page`, `envelope_page` (envelope, orthogonal and oblique share it) |
| Theorems | `theorems_page` (interactive modes) |
| Catalog workbenches | `topic_workbench_page`, which hosts all 32 linear-algebra workbenches plus every other topic workbench |

What the shell gives each page identically:

- Input card on the left, answer on the right at ≥ 940 dp; one column below.
- `Ctrl/Cmd+Enter` solves, `Ctrl/Cmd+L` and `Ctrl/Cmd+E` focus the first input,
  `Ctrl/Cmd+Shift+Backspace` clears.
- The split position is remembered per workbench for the session.
- A real empty state — “The answer appears here” / “Type a problem and press
  Solve.” — instead of an empty right column.
- One place for the divider's screen-reader label and the responsive
  breakpoint.

`ExpressionField`, `LabelledField` and `MatrixInput` gained an optional
`focusNode`, so the shortcut lands in the first real field of every page.

## Matrix editor

`MatrixInput` is now keyboard-usable and accepts pasted blocks:

- **Tab / Shift+Tab** move through the cells in reading order
  (`FocusTraversalGroup` + `TextInputAction.next`).
- **↑ / ↓** move between rows; **Enter** moves down one cell.
- **Ctrl/Cmd+V** pastes a block starting at the focused cell. Tabs, newlines,
  `;`, `،`, `,` and Arabic comma are understood, so a spreadsheet copy or
  `1, 2; 3, 4` lands in the right cells.
- A paste larger than the current grid grows the grid (up to the existing
  8 × 8 limit) instead of truncating at the visible cells.
- A paste button next to Clear does the same from the clipboard at cell (1,1),
  for readers who do not use the keyboard shortcut.

The compact text form (`a, b; c, d`) is unchanged; the grid is still the only
place that assembles it, and the engine contract is untouched.

## Verification

- `flutter analyze --no-pub`: no issues.
- `flutter test --no-pub`: 482 tests pass.
- New matrix tests: pasted tab/newline block, paste at the edge grows the grid,
  Tab and arrow-key movement, plus the pasted-block parser.
- Existing navigation, topic-workbench and curriculum tests all pass with the
  new shell; no golden changed.

## Limits

- The grid is clamped at 8 × 8. A larger pasted block is cut at the limit, not
  rejected; the limit is the same one the row/column pickers expose.
- A comma-only paste inside a cell is not auto-split because a comma is legal
  inside an expression (`f(x, y)`). The paste button handles comma-only rows.
- Long-press alternates on the math keypad still have no keyboard equivalent.

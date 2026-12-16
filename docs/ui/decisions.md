# UI decisions

Decisions made while implementing `INFINIT_UI_UX_PLAN.md`. Each one records the
alternative that was rejected, so a later reader can tell a choice from an
accident.

## UI-001 — One navigation model: header + drawer

Kept the drawer on every width. Removed the permanent side rail at ≥1320 dp and
the bottom `NavigationBar` on phones. The plan's rule is one place to learn;
three synchronised catalogues were the source of the ordering bugs.

Rejected: rail on desktop plus drawer on mobile. It duplicates the catalogue and
makes the desktop and mobile builds diverge again.

## UI-002 — Drawer is destinations, not the tree

Drawer rows: Lab, Search, All modules, Study library, Favorites, Settings, About,
then five quick areas (Differential equations, Calculus, Linear algebra,
Applications, Geometry), then theme and language. The complete module tree is
the All modules page and the command palette.

Rejected: keeping the collapsible tree in the drawer. It is a file browser; it
requires knowing the classification before searching.

## UI-003 — No first-run tour

The old modal tour was removed with the navigation it described. The Lab is the
tutorial now: the ask bar, areas and examples are visible on first frame.

## UI-004 — Header carries the page name

The header takes a `title`: the Lab brand on home, the destination name on
inner pages, with a back arrow to the Lab. On phones the settings icon is
hidden on inner pages (the drawer still has a labelled Settings row) so a long
name such as "Solve an equation" is shown in full instead of ellipsised. On
≥880 dp the search icon is replaced by the palette field; showing both was
redundant.

Rejected: shrinking the title with `FittedBox` (it rendered at ~10 px) and
ellipsising it (it read "Solve an e…"). Hiding the back arrow was rejected too,
because it is the fastest way back on an inner page.

## UI-005 — Brand: concept A, flat

The mark is the lemniscate ribbon with a node, drawn from geometry in
`app/tool/build_brand.py`. It is one ink colour (plus accent in the accent
variant), has no gradient, glow or shadow, reads at 16 px, and has a monochrome
variant for Android's monochrome icon and the Windows tray-sized icon.

Rejected: B (two arcs) and C (monogram) because both lose the infinity reading
at small sizes; see `docs/brand/decisions.md`.

## UI-006 — Goldens are the screenshot record

The existing `ux_matrix_test.dart` matrix (home, workbench, settings × three
widths × light/dark × four languages) was regenerated after the rebuild and is
the committed before/after record. A scripted live-device screenshot pass is
still Phase 8 work and is not claimed here.

## UI-007 — New strings go to en + fa only

Fifty new keys were added to `en.json` and `fa.json` (now 4279 keys each) and
appended to `## Complete list` in `reports/i18n_gaps.md`. The other ten
catalogues keep their existing fallback until a translator touches them; the
English fallback baseline did not grow.

## UI-008 — Favorites is the place for undo

The solved-problem history was removed: it filled with work the reader only
looked at, and the same problem could be reopened from the workbench anyway.
Favorites remain, and the Favorites page is their full list. Deleting one
removes it immediately and offers a SnackBar Undo, backed by
`removeFavorite` / `restoreFavorite` on `AppSettings`. The Lab keeps a short
favorites strip; the page is the bulk view.

## UI-009 — Accessibility is a build gate

Header and ask-bar icon buttons keep a 48 px tap target even though the visible
circle is 40 px (Material's padded tap target). A formula in the home examples
row is wrapped in `FittedBox(fit: scaleDown)` so 200 % text never overflows.
`flutter test test/a11y_test.dart` covers both.

## UI-010 — Tap target vs. visual size

Two values are intentional: circle 40, hit area 48. Do not "fix" the 40 by
shrinking the target; `a11y_test` measures the semantics rect.

## UI-011 — No core or contract changes

The solver, the JSON ABI and `core/` are untouched. The UI reads the same
results it did before; `scanExpression` only gained an optional `source:` so the
Lab can open the camera or ink board directly.

## UI-012 — Four to six examples per workbench

Every workbench example row was trimmed to 4–6 chips, one per family the engine
actually distinguishes (ODE: separable, linear, Clairaut, exact form, a
constant-coefficient second-order equation). The old lists grew by accretion —
the ODE page had 21 chips in five rows — and pushed the Solve button below the
fold. The six chips in ODE are the smallest set that still reaches every
classification branch.

## UI-013 — The keypad is five tabs, not forty keys

Numbers, Functions, Calculus, Symbols and Letters. The keypad opens on
Numbers, a long press inserts the key's alternate, and the alternate is the
semantics hint. A flat list forced a phone reader to scroll to reach `sin`; the
tabs keep every family one tap away without shrinking the keys below 42 px.

## UI-014 — Steps, Graph and Families share one control

Steps is the default and the answer card always sits above the control. Graph
is built lazily, only when selected: it is the most expensive widget on the
page. Families only appears when the engine named another form, a branch or a
singular solution — never as an empty tab. When Steps is switched off in
settings, the control starts with Graph instead of an empty first segment.

## UI-015 — Verification is the last timeline node

The substitution checks used to be a separate card below the steps. They are
now “Check by substitution”, the last node of the solution path, with warnings
and assumptions in their own card underneath. Two cards saying “Validation”
next to each other was redundant.

## UI-016 — Exact and approximate never share a treatment

`numeric_only` answers get an “Approximate (RK4)” badge on the answer card, a
warning border, no Verified badge, and a note above the graph. This is stronger
than the previous single badge inside the numerical block, because the reader
sees the distinction before reading the formula.

## UI-017 — No implicit-multiplication “fix”

The plan assumed the parser rejects `2x`. It does not: the engine parses
juxtaposition and reports the rewrite in `interpreted_as` (`2x(x+1)` becomes
`2*x*(x + 1)`), which the live preview already shows. The one-tap
`2x → 2*x` correction was implemented, measured against the engine, and removed
before commit rather than shipping a fix for a failure that cannot happen. The
behaviour is pinned in `test/native_engine_test.dart`.

## UI-018 — One workbench shell for every solver page

Every page with a `ResultView` returns a `TwoPaneWorkbench`: input, answer and
graph in one column at every width, shared shortcuts and a shared empty state.
The shell already existed; the phase-4 work moved the remaining calculus,
applications, geometry and theorem pages onto it, and moved the generic topic
workbench onto it, which covers all 32 linear-algebra workbenches at once. New
pages should not hand-build a `Column` of input card and result. The old
≥ 940 dp side-by-side split was removed in D-103: it squeezed the plot and
forced two scroll areas.

## UI-019 — The matrix grid behaves like a spreadsheet

Tab/Shift+Tab traverse cells, ↑/↓ move between rows, Enter moves down, and
Ctrl/Cmd+V pastes a block from the focused cell. A paste can grow the grid up to
the existing 8 × 8 limit. `,` inside a cell is left alone because it is legal
inside an expression; the paste button covers comma-only blocks.

## UI-020 — The review screen names its reader everywhere

Every reading shows a compact "Read by the template scanner / neural model" line
on the camera confirmation card and on the full review screen. The model path
keeps its warning; the template path is named too, because "which reader ran"
is part of judging the result. Low-confidence symbols carry a warning icon in
addition to the thicker box, so the cue is not colour-only.

## UI-021 — The ink board returns its reading, not just pixels

`HandwritingBoardPage` pops a `BoardCapture` with the raster and the reading
that belongs to it. `ScanFlowPage` accepts an `initialReading` and opens the
review screen directly, so a per-symbol fix on the board is not undone by a
second recognition pass. A reading from a stale revision is dropped and the
normal recognition path runs instead.

## UI-022 — The home wordmark follows the locale

The home header used the SpaceGrotesk wordmark with a forced left-to-right
direction in every language. SpaceGrotesk has no Arabic glyphs, so Persian and
Arabic showed boxes on the wrong side. The wordmark face and LTR direction now
apply only to LTR locales; RTL titles use Vazirmatn and the interface
direction. The 12 affected home goldens were regenerated in the same commit.

## UI-023 — A matrix reads left-to-right in every language

The grid inherited the interface direction, so under RTL the first cell sat on
the right and the rows read backwards. The grid is wrapped in an explicit
`Directionality(textDirection: TextDirection.ltr)`; the labels, hints and
buttons around it stay mirrored. `matrix_input_test.dart` asserts the cell
order under an RTL parent.

## UI-024 — Palette symbols must typeset, not throw

The ink palette sent a bare `\sqrt` to the typesetter, which painted "Parser
Error: Expected group after \sqrt" on the button. The palette now sends
`\sqrt{\ }`, and every symbol chip falls back to its ink glyph if typesetting
ever fails, so a button never shows an error string. `board_test.dart` asserts
the radical is typeset and no parser error appears.

## UI-025 — Store screenshots come from the widget tree

`store_screens_test.dart` captures the real screens with fixed inputs and
settings, gated by `INFINIT_CAPTURE=1`, instead of photographing a device by
hand. Captions live in `docs/store/myket/captions.json` because the i18n guard
keeps Persian out of Python; `scripts/common/make_store_assets.py` only frames and
composites. Raw captures are intermediate and ignored by Git.

## UI-026 — Numeric runs are isolated inside translated sentences

A coordinate pair rendered inside a Persian sentence is a weak left-to-right
run, so the bidi algorithm moved the minus sign after the digits: the graph
legend read `(4.29-, 0)`. The point is wrapped in a first-strong isolate
(U+2066 … U+2069). The same pattern is used for the solve-time badge; new
translated sentences that embed a signed number should do the same.

## UI-027 — The answer offers the next step, not a menu

The free-form answer used to end at the value. It now ends with a small row of
action chips: factor, expand, derivative, integral and solve = 0. Each chip
submits a canonical call against the expression the reader typed, so the result
column stays a conversation with one problem rather than a directory of tools.
Chips only appear for a successful result and only when the input is not
already an equation; "solve = 0" is hidden when one is. The behaviour now lives
in the notebook result, the app's one free-form surface.

## UI-028 — The home is a command bar, not a tour

The hero now carries three equal actions — Scan, Write, Upload — and the three
fit one 104 dp column each on a desktop window without turning into icons. The
home prompt is the one typing target; it opens the notebook rather than
repeating the same field on a second page. The cell carries its own compact
hint because it accepts a whole expression and definitions.

Home examples follow the workbenches that exist, not the oldest ones:
derivative and integral samples gave way to the triangle solver, triangle
centres and circle theorems, and the geometry area card and drawer hint now
describe triangles, circles, polygons and coordinate geometry instead of the
ODE geometry they no longer lead to. The area cards allow a three-line title,
which keeps «حساب دیفرانسیل و انتگرال» intact on a 360 dp phone. The drawer's
Search row sits before Notebook, because search is how a reader finds a
module they cannot name from memory.

The keyboard shortcuts moved out of the page shell and above
`DesktopViewport`. The old `Focus(autofocus: true)` subtree lost focus as soon
as the screen-space zoom bar was tapped, and every shortcut stopped with it;
the root `CallbackShortcuts` scope now owns them regardless of which window
layer has focus.

## UI-029 — A module can be bookmarked, not just a solved problem

The Favorites destination used to collect only answers, so a workbench the
reader returns to every day had no shortcut. Section-home rows, the
linear-algebra shelves and the module-directory cards now carry the same
bookmark control a result does. The saved list keeps page indices in a
separate `module_favorites` preference and renders them under "Favorite
modules" above "Saved problems"; removing one offers the same undo as a
problem. A bookmark remembers the destination, not a stale input.

## UI-030 — The notebook is the one free-form surface

The separate "Solve anything" page and the notebook both accepted arbitrary
math, and their routing knowledge had already drifted: one knew about matrix
text and ODE notation that the other did not. There is now one free-form
surface. The notebook owns cells, definitions, execution order, stale answers
and undo; guided workbenches keep their forms and their topic-specific plots.

Page ID 165 stays as a redirect because it lives in persisted start-page and
navigation state. Opening it lands on the notebook, and the start-page list
offers only `Notebook` (263) so one page does not appear under two names. The
notebook hands every cell to `calc_kernel`; bare matrix literals and
differential equations use the same library's matrix and ODE entries because
the algebra entry treats `y'` as a symbol and would return a wrong root set.




## UI-031 — The notebook is a workspace, not a scratchpad

Markdown cells make the notebook explainable: a cell toggles between its editor
and a rendered view, and only an empty or focused markdown cell shows the raw
text. The page keeps code cells compact by moving cell type, duplicate and
delete into one menu instead of four toolbar icons.

Files are deliberate. Autosave protects the working document, while Save,
Save as, Open, New, Import and Export stay in one file menu. Import accepts an
`infinit.notebook/1` JSON document and refuses anything else; HTML export uses
print styles so a reader gets a PDF from the browser's print dialog without a
second renderer in the app.

Session state stays visible instead of hidden in a kernel: the session strip
lists definitions, the inspector explains where each came from, and the history
panel inserts real `Out[n]` references. A missing reference is an error the
reader can correct, never a silently free symbol.

Stale marking now follows the names a cell actually read. Undoing a deletion
restores the same fingerprint, so the answer returns to current without a
re-run; changing an unrelated definition no longer paints the whole notebook
stale.

## UI-032 — The home notebook is the workspace; the rest are plugins

The Home page keeps the notebook embedded at the top as the primary workspace,
so opening the app lands on a usable cell without a separate page. The other
entry points below it are secondary plugins: the alternate input paths
(scan, handwrite, upload), favourite problems, and the six area cards. Scan and
upload never move inside a cell; a cell holds only its math source.

The old example list and the "How to read a solution" card are removed from
Home. Workbench-level examples and the shared `LearningCard` stay where they
are; the catalogue keys are left in place. The home goldens for the matrix were
regenerated after this change.

## UI-033 — Compact notebook controls, device exports, and multi-level undo

The notebook page drops the top hint paragraph and keeps its controls compact:
the toolbar wraps in two short rows, and on phone widths the secondary actions
(clear outputs, variables, history, undo) collapse to 48×48 icon buttons with
tooltips, while wider screens keep their text labels. Both layouts preserve the
minimum touch target.

Exports stay offline and reach real device storage: Android writes through the
native `save_export` channel into `Download/Infinit/` (MediaStore on API 29+,
app documents as fallback), and the snackbar shows the saved path. JSON exports
use the `.json` extension. Markdown export keeps notes verbatim, fences code
cells as ` ```infinit `, and quotes outputs and steps; HTML and JSON remain
available in the same file menu.

Undo is now a bounded stack of twenty structural operations covering delete,
reorder and code/markdown kind switch. Reverting a kind switch restores the
cell's outputs and definitions when its source is unchanged; reverting a
deletion restores the same fingerprint so the answer can become current again.

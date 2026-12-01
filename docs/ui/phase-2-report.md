# Phase 2 report — app shell and Lab

Status: **done** for the shell and the Lab; the wide two-pane layout inside
Solve was not built (see "Not done").

## Shell

- One header on every width: hamburger, page name (or the brand on the Lab),
  back arrow on inner pages, search, settings. No bottom bar, no permanent rail.
- Drawer destinations: Lab, All modules, Study library, History, Search,
  Settings, About; quick areas for the five big families; theme switch and
  language dialog at the bottom. The drawer is a `SingleChildScrollView` so its
  last rows are built even on short screens.
- `Ctrl/⌘ K` opens the command palette; `Ctrl/⌘ B` toggles the drawer; `Esc`
  closes either. The palette searches every leaf in the tree.
- All modules page is the searchable, grouped directory of every page index,
  and its index list is asserted against the navigation tree in
  `navigation_test.dart`.
- Header title mapping: Lab, Settings, History, About, Study library, the module
  label, else "Modules".
- On phones (<700 dp) the settings icon is hidden on inner pages so a long page
  name fits; Settings remains a labelled row in the drawer. On ≥880 dp the
  palette field replaces the search icon.
- Removed: `_SideNav`, `_SideNav`'s search launcher, `_DrawerNode`, the drawer
  breadcrumb, the first-run dialog and the old home hero/form cards.

## Lab

- Ask bar: type (opens Solve), scan (camera flow), write (ink flow), each routed
  through `scanExpression(..., source:)`.
- Continue strip: recent and favourite problems, with a See all link to History.
- Areas: six cards, each with a one-line plain-language blurb; the sixth card
  opens All modules.
- Examples: five seeded inputs that open the right workbench.
- "How to read a solution": three points about answer, steps and validation.
- Empty state explains itself; no tour.
- Every workbench example row was cut to 4–6 chips (ODE: 21 → 6), one per
  family the engine distinguishes.

## Not done

- The plan's two-pane Solve/workbench layout on wide windows was not built.
- No live screenshots from a device; the golden matrix is the visual record.

## Verification

- `flutter analyze --no-pub` → no issues.
- Full suite: 475 tests passing.
- `navigation_test.dart` covers: no bottom dock, no rail on wide screens, the
  drawer destinations exist, the directory opens and searches, the current
  module and its typed input survive a resize.

# Behavior-preserving refactor plan

This is a living checklist for decomposing the largest modules without
changing public behavior. Every slice must compile, pass its focused tests,
and keep the C ABI, JSON contracts, routes, localization keys, and Dart APIs
unchanged. A facade file stays in place when existing imports depend on it.

## Baseline

Recorded before the first extraction, at `e633ccd`:

- Native: `ctest --test-dir core/build` — 277/277 passed.
- Flutter: `flutter test` — 695 passed, 13 skipped.
- Analyze: 0 errors, 0 warnings, 158 informational deprecation notices.
- Audits: all `scripts/audit/check_*.sh` passed.
- Python oracle: 801 passed, 5 skipped, 4 pre-existing failures in
  `tests/test_linalg_suite.py` and `tests/test_matrix_topics.py` that are
  unrelated to this work (empty-matrix validation and a suite-size guard);
  the CI job runs `pytest` from `python/`, not from the repository root.

## Flutter (`app/lib`)

| File | Responsibility | Proposed modules | Status |
| --- | --- | --- | --- |
| `src/charts.dart` | Plot data, layout, painters, chart widgets | `charts/plot_models.dart` (data types), `charts/plot_canvas.dart` (frame, MathPlot, painter), `charts/plot_widgets.dart` (curve/field/multi/ODE plots), `charts/plot_3d.dart` (surface/geometry), `charts/plot_stats.dart` (distribution/regression/graph) | complete |
| `src/widgets.dart` | Shared result and teaching widgets | `widgets/learning.dart`, `widgets/result_view.dart`, `widgets/steps.dart`, `widgets/feedback.dart` | complete |
| `main.dart` | App shell, routing, drawer, command palette, page factory | `app/navigation.dart`, `app/command_palette.dart`, `app/header.dart`, `app/home.dart`, `app/status_bar.dart`; shell and `HomeScreenState` stay in `main.dart` | complete |
| `src/topic_catalog.dart` | Topic metadata and workbench specs | `topic_catalog/models.dart` for spec/field types and shared field builders; the catalog map stays one data literal so entries cannot drift between fragments | complete |
| `src/scanner/scan_flow.dart` | Capture, recognition, review, validation | `scanner/scan_entry.dart` (sources and entry), `scanner/scan_flow_page.dart`, `scanner/scan_stages.dart`, `scanner/scan_crop.dart`, `scanner/scan_result.dart` | complete |
| `src/scanner/board.dart` | Board rendering and gestures | `scanner/board_page.dart` (state, gestures, recognition), `scanner/board_ink.dart` (typed keys and ink painter) | complete |

Rules for every Flutter slice:

- Keep the original file as a re-export facade while callers import it.
- Move code without renaming public widgets, routes, or state semantics.
- Do not change state-management patterns, async cancellation, or layout.
- Run widget tests, plot tests, and goldens after each slice.

## C++ (`core`)

| File | Responsibility | Proposed modules | Status |
| --- | --- | --- | --- |
| `src/topics.cpp` | Topic-specific calculators | split by topic family with a dispatch facade | pending |
| `src/ode.cpp` | ODE classification and solvers | classification, first-order solvers, higher-order solvers, step construction | pending |
| `src/linalg.cpp` | Linear algebra algorithms | factorization, solvers, decompositions, numeric utilities | pending |
| `src/geometry_*.cpp` | Geometry algorithms | keep domain boundaries; extract shared primitives only | pending |
| `calc_kernel/src/solveset.cpp` | Exact equation solving | polynomial, rational/radical, transcendental, inequality strategies | pending |

Rules for every C++ slice:

- Preserve exported symbols, diagnostic codes, exception mapping, exact
  arithmetic, and static/global state.
- Move implementations to `.cpp` files; avoid header-only expansion.
- Update CMake narrowly and rebuild all configured targets.
- Do not merge the ODE engine and the general calculator kernel.

## Verification policy

- Behavior changes are out of scope while decomposing files. Any defect found
  is documented and fixed in a separate, test-backed change.
- Existing tests stay; add focused characterization tests only where moved
  behavior is not already protected.
- Mathematical results are checked by symbolic residual where practical and
  by representative numerical checks otherwise.
- The Python/SymPy oracle remains optional and test-only; the shipped app does
  not depend on it.

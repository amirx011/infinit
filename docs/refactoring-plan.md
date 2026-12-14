# Behavior-preserving refactor plan

This is a living checklist for decomposing the largest modules without
changing public behavior. Every slice must compile, pass its focused tests,
and keep the C ABI, JSON contracts, routes, localization keys, and Dart APIs
unchanged. A facade file stays in place when existing imports depend on it.

## Baseline

Recorded before the first extraction, at `e633ccd`:

- Native: `ctest --test-dir core/build` — 277/277 passed.
- Flutter: `flutter test` — 706 passed, 13 skipped.
- Analyze: 0 errors, 0 warnings, 158 informational deprecation notices.
- Audits: all `scripts/audit/check_*.sh` passed.
- Python oracle: 801 passed, 5 skipped, 4 pre-existing failures in
  `tests/test_linalg_suite.py` and `tests/test_matrix_topics.py` (empty-matrix
  validation and a suite-size guard); the CI job runs `pytest` from `python/`,
  not from the repository root. Commit `103feaa` fixed the empty-matrix ones,
  so the oracle is now 805 passed, 5 skipped.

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
| `src/topics.cpp` | Topic-specific calculators | `src/topics/*.inc` fragments: helpers, ODE applications, linear algebra, series/PDE, transforms, boundary value, separation; the dispatcher stays in the facade | complete |
| `src/ode.cpp` | ODE classification and solvers | `src/ode/*.inc` fragments: helpers, first-order solvers, higher-order solvers, variable coefficients, public API, Wronskian/families, trajectories | complete |
| `src/linalg.cpp` | Linear algebra algorithms | `src/linalg/*.inc` fragments: core helpers, core topics, vector applications, decompositions, extensions, numeric methods, games and spectral theorem | complete |
| `src/discrete.cpp` | Exact discrete mathematics | `src/discrete/*.inc`: modular math, rational linear, recurrence helpers, combinatorics, number theory, recurrences, logic, relations, graphs | complete |
| `src/graph.cpp` | Plot sampling, domains, fields, surfaces, scenes | `src/graph/*.inc`: helpers, domain/sampling, field helpers, field/trajectory, surface, scenes | complete |
| `src/geometry_*.cpp` | Geometry algorithms | domain files stay separate; each is also split into `src/geometry_*/*.inc` sections (parsing, transforms, SVD/conic, solids, surfaces, scenes) | complete |
| `src/topics_discrete.cpp` | Discrete/probability workbenches | `src/topics_discrete/*.inc`: parsing, enumerative, number theory, logic, graphs, conditioning, distributions, statistics, Markov/moments, relations | complete |
| `src/api.cpp` | JSON C ABI | `src/api/*.inc`: tiny JSON, helpers, graph JSON, result JSON, request handling, response polish; exported C functions stay in the facade | complete |
| `src/calculus.cpp` | Differentiation and integration | `src/calculus/*.inc`: declarations, differentiation, integration | complete |
| `calc_kernel/src/calculus.cpp` | Calculus plugin (limits/integrals/series) | `calc_kernel/src/calculus/*.inc`: limit helpers, integration, series, plugin | complete |
| `calc_kernel/src/discrete_prob_plugin.cpp` | Discrete/probability plugin | `calc_kernel/src/discrete_prob_plugin/*.inc`: parsing, plugin | complete |
| `calc_kernel/src/solveset.cpp` | Exact equation solving | `calc_kernel/src/solveset/*.inc` fragments: helpers, polynomial/radical algebra, transcendental, inequality, solver | complete |

Files reviewed and deliberately left intact:

- `app/lib/src/topic_catalog.dart` still holds the catalogue as one data
  literal. Splitting it into spreads would let a duplicate key silently win at
  runtime, which a single literal rejects at analysis time. The spec types
  already live in `topic_catalog/models.dart`.
- `app/lib/src/widgets/result_view.dart` is one stateful widget whose private
  helpers are methods on `_ResultViewState`. Moving them out would change the
  class structure and state access, not just the file layout.
- `app/lib/app/navigation.dart` is a coherent drawer/route table; further
  splitting would separate entries from the routes they point at.

Rules for every C++ slice:

- Preserve exported symbols, diagnostic codes, exception mapping, exact
  arithmetic, and static/global state.
- Split one translation unit into fragments under a sibling directory and
  `#include` them from the facade, inside the existing namespace. The compiler
  sees the same token stream, so internal linkage, anonymous-namespace state,
  and behavior are unchanged. This is the C++ analogue of Dart's `part`.
- Update CMake only when a new translation unit is added; fragments need no
  build-system change.
- Rebuild all configured targets and run `ctest` plus the Python oracle after
  every C++ slice.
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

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

The tree is organized by vertical mathematical domain, with a narrow shared
core. A domain owns its pages, data and domain-only widgets; anything used by
two or more domains stays in `src/shared/`; the app shell lives in
`app/shell/`; the native bridge lives in `src/engine/`; and non-mathematical
product areas live in `src/features/`.

| File | Responsibility | Proposed modules | Status |
| --- | --- | --- | --- |
| `src/charts.dart` | Plot data, layout, painters, chart widgets | `src/shared/charts/`: `plot_models.dart` (data types), `plot_canvas.dart` (frame, MathPlot, painter), `plot_widgets.dart` (curve/field/multi/ODE plots), `plot_3d.dart` (surface/geometry), `plot_stats.dart` (distribution/regression/graph) | complete |
| `src/widgets.dart` | Shared result and teaching widgets | `src/shared/widgets/`: `learning.dart`, `result_view.dart`, `steps.dart`, `feedback.dart`, `choice_picker.dart`, `math_text.dart` | complete |
| `main.dart` | App shell, routing, drawer, command palette, page factory | `app/shell/`: `navigation/navigation.dart`, `navigation/page_ids.dart`, `command_palette.dart`, `header.dart`, `home.dart`, `status_bar.dart`, `app_state.dart`, `desktop_viewport.dart`; `main.dart` keeps the entry point and `HomeScreenState` | complete |
| `src/topic_catalog.dart` | Topic metadata and workbench specs | `src/shared/catalog/topic_catalog.dart` and `models.dart`; the catalog map stays one data literal so duplicate keys fail at analysis time | complete |
| `src/scanner/scan_flow.dart` | Capture, recognition, review, validation | `src/features/scanner/flow/`: `scan_entry.dart` (sources and entry), `scan_flow_page.dart`, `scan_stages.dart`, `scan_crop.dart`, `scan_result.dart`, `scan_button.dart`, `scan_confirm.dart`, `scan_flow.dart` | complete |
| `src/scanner/board.dart` | Board rendering and gestures | `src/features/scanner/board/`: `board_page.dart` (state, gestures, recognition), `board_ink.dart` (typed keys and ink painter), `board_store.dart` | complete |
| tool pages (`src/pages/`) | One file per workbench | `src/domains/<domain>/pages/` for calculus, differential equations, linear algebra and geometry; generic workbenches stay in `src/shared/workbenches/` | complete |
| `src/models.dart` | Shared JSON-contract model types | `src/shared/models/`: `result.dart` (Ex/Step/Check/SolveResult), `plot_models.dart` (sample/field/trajectory/surface/curve3D), `geometry.dart` (2D scene primitives), `values.dart` (list coercions); `models.dart` is an export barrel | complete |
| product areas | Scanner UI, study library, notebook, saved problems, settings, about | `src/features/<area>/` | complete |
| notebook workspace | Markdown cells, store/export, matrix tables, plots, inspector, history, precise staleness | `src/features/notebook/` | complete |
| notebook session | Stateless `env` contract, exact ODE env expansion, lazy session regexes; no native session object | `core/calc_kernel/`, `core/src/api/` | complete (Phase 3 measured) |

Rules for every Flutter slice:

- Keep the original file as a re-export facade while callers import it.
- Move code without renaming public widgets, routes, or state semantics.
- Do not change state-management patterns, async cancellation, or layout.
- Run widget tests, plot tests, and goldens after each slice.
- Update every `part`, `part of`, `import`, `export`, audit script and test
  import that names a moved path in the same change.

## C++ (`core`)

| File | Responsibility | Proposed modules | Status |
| --- | --- | --- | --- |
| `src/workbenches/topics.cpp` | Topic-specific calculators | dispatcher stays in `workbenches/topics.cpp`; implementations live in their mathematical domain (`differential_equations/workbenches/`, `algebra/linear_algebra/`, `analysis/transforms/`, `probability/workbenches/`, `statistics/workbenches/`, `discrete_mathematics/workbenches/`) | complete |
| `src/differential_equations/ode/*.cpp` | ODE classification, solvers and API | same directory `internal.hpp`: helpers, first-order solvers, higher-order solvers, variable coefficients, public API, Wronskian/families, trajectories, series, linear systems | complete |
| `src/algebra/linear_algebra/linalg.cpp` | Linear algebra algorithms | sibling modules + `internal.hpp`: core helpers, core topics, vector applications, decompositions, extensions, numeric methods, games and spectral theorem | complete |
| `src/discrete_mathematics/engine/*.cpp` | Exact discrete mathematics | same directory `internal.hpp`: modular math, rational linear, recurrence helpers, combinatorics, number theory, recurrences, logic, relations, graphs | complete |
| `src/visualization/plotting/*.cpp` | Plot sampling, domains, fields, surfaces, scenes | same directory `internal.hpp`: helpers, domain/sampling, field helpers, field/trajectory, surface, scenes, 3D curve/surface/implicit meshes | complete |
| `src/geometry/*` | Geometry algorithms | `plane/`, `solid/`, `analytic/`, `projective/`, `differential/` each with a local `internal.hpp` (parsing, transforms, SVD/conic, solids, surfaces, scenes) | complete |
| `src/workbenches/discrete_probability/topics_discrete.cpp` | Discrete/probability workbenches | dispatcher in `workbenches/discrete_probability/`; implementations in `discrete_mathematics/workbenches/`, `probability/workbenches/`, `statistics/workbenches/` plus local `internal.hpp` | complete |
| `src/api/api.cpp` | JSON C ABI | sibling `api/*.cpp` + `internal.hpp`: tiny JSON, helpers, graph JSON, result JSON, request handling, response polish; exported C functions stay in `api.cpp` | complete |
| `src/analysis/calculus/*.cpp` | Differentiation and integration | `analysis/calculus/*.cpp` + `internal.hpp`: differentiation, integration, limits, applications/topics; `calculus.cpp` facade removed | complete |
| `calc_kernel/src/calculus/calculus.cpp` | Calculus plugin (limits/integrals/series) | `calc_kernel/src/calculus/*.cpp` + `internal.hpp`: limit helpers, integration, series, plugin | complete |
| `calc_kernel/src/probability_statistics/discrete_probability/discrete_prob_plugin.cpp` | Discrete/probability plugin | sibling `parsing.cpp`, `plugin.cpp` + `internal.hpp`: parsing, plugin | complete |
| `calc_kernel/src/algebra/equations/solveset.cpp` | Exact equation solving | `calc_kernel/src/algebra/equations/*.cpp` + `internal.hpp`: helpers, polynomial/radical algebra, transcendental, inequality, solver | complete |

Files reviewed and deliberately left intact:

- `app/lib/src/shared/catalog/topic_catalog.dart` still holds the catalogue as
  one data literal. Splitting it into spreads would let a duplicate key
  silently win at runtime, which a single literal rejects at analysis time. The
  spec types already live in `topic_catalog/models.dart`.
- `app/lib/src/shared/widgets/result_view.dart` is one stateful widget whose
  private helpers are methods on `_ResultViewState`. Moving them out would
  change the class structure and state access, not just the file layout.
- `app/lib/app/shell/navigation/navigation.dart` is a coherent drawer/route
  table; further splitting would separate entries from the routes they point
  at.

## Dart domain map

`app/lib` is a vertical-slice tree. Each domain owns its pages and data;
`main.dart`/`page_ids.dart` map navigation entries to those pages, and
`src/shared/catalog/topic_catalog.dart` stays a single shared data literal so a
duplicate topic id fails at analysis time instead of silently winning at
runtime. Adding a domain means adding its `src/domains/<domain>/` slice and a
navigation arm, not another dispatcher inside the catalog.

- `src/domains/calculus/` — limits, derivatives, integrals, series, behaviour,
  tangent/related rates, optimization, partial derivatives, theorems.
- `src/domains/differential_equations/` — ODE and Wronskian workbenches.
- `src/domains/linear_algebra/` — matrix and linear-system workbench.
- `src/domains/geometry/` — 3D curve/surface pages and their painters.
- `src/shared/workbenches/` — `topic_workbench_page` and `coming_soon_page`,
  which dispatch across domains.
- `src/shared/models/`, `catalog/`, `widgets/`, `charts/`, `editor/`, `i18n/`,
  `ui/`, `ux/` — narrow shared core.
- `src/engine/native_engine.dart` — the one FFI/isolate bridge.
- `src/features/` — scanner, study, notebook, saved, settings and about.

Rules for every C++ slice:

- Preserve exported symbols, diagnostic codes, exception mapping, exact
  arithmetic, and static/global state.
- Keep the public entry/dispatch file (for example `topics.cpp`, `api.cpp`,
  `ode/api.cpp`) as a real translation unit. Put implementation in sibling
  domain `.cpp` files with one `internal.hpp` for declarations shared across
  those TUs. Private helpers, constants, and types live in a `*_detail`
  namespace with hidden visibility; never add implementation fragments as
  `.inc` files. The only `.inc` left is the one-file test fixture
  `core/test/sweep_cases.inc`, enforced by `scripts/audit/check_sources.sh`.
- The conversion is staged: 4a splits every `.inc` fragment into a real
  translation unit and an internal header; 4b groups the sources into domain
  OBJECT libraries so every translation unit is compiled once and linked into
  both the static and shared engine; 4c moves the sources under their
  mathematical domain (`core/src/foundation/`, `analysis/`,
  `differential_equations/`, `geometry/`, `algebra/`, `discrete_mathematics/`,
  `probability/`, `statistics/`, `visualization/`, `workbenches/`, `api/`, and
  the matching calc-kernel branches) and includes internal headers by
  root-qualified domain path. `core/src/README.md` and
  `core/calc_kernel/src/README.md` index the tree.
- Add every new `.cpp` to the domain source list in `core/CMakeLists.txt` or
  `core/calc_kernel/CMakeLists.txt`. Keep scanner/ONNX/OpenCV compile
  definitions and include directories on the scanner and API targets that need
  them, not on every domain.
- Rebuild all configured targets and run `ctest`, the audit guards, and the
  Python oracle after every C++ slice. Compare the shared library's exported
  symbols when a slice touches visibility or namespace structure.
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

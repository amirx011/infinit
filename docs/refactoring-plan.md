# Behavior-preserving refactor map

This is the map of the completed decomposition of the largest modules. The
decomposition kept public behavior unchanged: every slice compiled, passed its
focused tests, and preserved the C ABI, JSON contracts, routes, localization
keys, and Dart APIs. A facade file stays in place when existing imports depend
on it.

Run the test commands for current counts; do not carry stale gate numbers in
this document.

## Flutter (`app/lib`)

The tree is organized by vertical mathematical domain, with a narrow shared
core. A domain owns its pages, data and domain-only widgets; anything used by
two or more domains stays in `src/shared/`; the app shell lives in
`app/shell/`; the native bridge lives in `src/engine/`; and non-mathematical
product areas live in `src/features/`.

| File | Responsibility | Proposed modules | Status |
| --- | --- | --- | --- |
| `src/charts.dart` | Plot data, layout, painters, chart widgets | `src/shared/charts/`: `plot_models.dart` (data types), `plot_canvas.dart` (frame, MathPlot, painter), `plot_widgets.dart` (curve/field/multi/ODE plots), `plot_3d.dart` (surface/geometry), `plot_stats.dart` (distribution/regression/graph) | complete |
| `src/widgets.dart` | Shared result and teaching widgets | `src/shared/widgets/`: `learning.dart`, `result_view.dart` (composition), `result_answer_card.dart` (answer-card body), `result_scopes.dart`, `result_tabs.dart`, `result_solution_plan.dart`, `result_specialized_answers.dart`, `steps.dart`, `feedback.dart`, `choice_picker.dart`, `math_text.dart` | complete |
| `main.dart` | App shell, routing, drawer, command palette, page factory | `app/shell/`: `navigation/navigation.dart`, `navigation/page_ids.dart`, `command_palette.dart`, `header.dart`, `home.dart`, `status_bar.dart`, `app_state.dart`, `desktop_viewport.dart`, `infinit_app.dart`, `home_screen.dart` (`HomeScreen`/`HomeScreenState`), `page_factory.dart`, `shortcuts_dialog.dart`, `assistant_scanner_wiring.dart`; `main.dart` keeps the entry point and bootstrap | complete |
| `src/topic_catalog.dart` | Topic metadata and workbench specs | `src/shared/catalog/topic_catalog.dart` aggregates domain part maps (`ode_catalog.dart`, `linear_algebra_catalog.dart`, `dynamical_systems_catalog.dart`, `transforms_catalog.dart`, `pde_catalog.dart`, `special_functions_catalog.dart`, `bvp_catalog.dart`, `calculus_catalog.dart`, `geometry_elementary_catalog.dart`, `geometry_analytic_catalog.dart`, `discrete_mathematics_catalog.dart`, `probability_statistics_catalog.dart`) in original order; `app/test/topic_catalog_integrity_test.dart` guards duplicate keys and key order against the baseline | complete (owner approved override of prior single-literal decision) |
| `src/scanner/scan_flow.dart` | Capture, recognition, review, validation | `src/features/scanner/flow/`: `scan_entry.dart` (sources and entry), `scan_flow_page.dart`, `scan_stages.dart`, `scan_crop.dart`, `scan_result.dart`, `scan_button.dart`, `scan_confirm.dart`, `scan_flow.dart` | complete |
| `src/scanner/board.dart` | Board rendering and gestures | `src/features/scanner/board/`: `board_page.dart` (state, gestures, recognition), `board_ink.dart` (typed keys and ink painter), `board_store.dart` | complete |
| tool pages (`src/pages/`) | One file per workbench | `src/domains/<domain>/pages/` for calculus, differential equations, linear algebra and geometry; generic workbenches stay in `src/shared/workbenches/` | complete |
| `src/models.dart` | Shared JSON-contract model types | `src/shared/models/`: `result.dart` (Ex/Step/Check/SolveResult), `plot_models.dart` (sample/field/trajectory/surface/curve3D), `geometry.dart` (2D scene primitives), `values.dart` (list coercions); `models.dart` is an export barrel | complete |
| product areas | Scanner UI, study library, notebook, saved problems, settings, about | `src/features/<area>/` | complete |
| `src/features/assistant/pages/model_manager_page.dart` | Model manager screen state and views | part mixins over a private state base: `model_manager_actions.dart`, `model_manager_widgets.dart`, `model_manager_catalog_view.dart`, `model_manager_installed_view.dart`, `model_manager_huggingface.dart` | complete |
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
| `src/algebra/linear_algebra/advanced.cpp` | Advanced linear algebra workbenches | flat siblings `advanced_exact_topics.cpp`, `advanced_dense_decompositions.cpp`, `advanced_eigenvalues.cpp`, `advanced_sparse_matrix.cpp`, `advanced_sparse_preconditioners.cpp`, `advanced_sparse_iterative.cpp`, `advanced_sparse_complex.cpp` + `internal.hpp`; the public `linalg_adv` sparse-solve API stays in `advanced.cpp` | complete |
| `calc_kernel/src/workbenches/workbench_bridge.cpp` | `WorkbenchBridgePlugin` dispatch | flat siblings `matrix_exact.cpp`, `system_solver.cpp`, `advanced_linalg_bridge.cpp` + `internal.hpp`; plugin dispatch stays in `workbench_bridge.cpp` | complete |
| `src/differential_equations/ode/higher_order.cpp` | Higher-order ODE solvers | flat siblings `undetermined_coefficients.cpp`, `variation_of_parameters.cpp`, `order_reduction.cpp`, `cauchy_euler.cpp` | complete |
| `src/differential_equations/pde/pde_advanced.cpp` | Advanced PDE topic workbenches | flat siblings `pde_heat_kernel.cpp`, `pde_characteristics.cpp`, `pde_polar_spherical.cpp`, `pde_poisson_helmholtz.cpp` + `internal.hpp` | complete |
| `src/geometry/plane/geometry_basic.cpp` | Plane geometry topic workbenches | flat siblings `geometry_lines.cpp`, `geometry_triangles.cpp`, `geometry_circles.cpp`, `geometry_polygons.cpp`, `geometry_similarity.cpp` + `internal.hpp` | complete |
| `src/differential_equations/boundary_value/bvp_advanced.cpp` | Advanced BVP topic workbenches | flat siblings `bvp_shooting.cpp`, `bvp_collocation.cpp`, `bvp_beam.cpp`, `bvp_symbolic.cpp` + `internal.hpp` | complete |
| `src/probability/engine/probability.cpp` | Exact/certified probability engine: conditioning, distributions, numeric helpers, statistics, Markov chains | flat siblings `probability_numeric.cpp` (special functions, numeric distributions, quantiles), `probability_statistics.cpp` (descriptive statistics, regression, hypothesis tests, confidence intervals), `probability_markov.cpp` (rational matrices and Markov chains) + `internal.hpp`; `probability.cpp` keeps conditioning, discrete distributions/moments and symbolic topic entry points | complete |
| `src/algebra/linear_algebra/numeric_methods.cpp` | Numeric linear algebra workbenches | flat siblings `numeric_decompositions.cpp` (positive definite, SVD helpers, norms), `numeric_spectral.cpp` (power iteration, QR helpers/algorithm) + existing `internal.hpp` declarations; `numeric_methods.cpp` keeps iterative solvers, linear programming and matrix games | complete |
| `src/probability/workbenches/more_distributions.cpp` | Extra distribution workbenches: parsing/certificate helpers, univariate families, multinomial/bivariate normal, family relations and dispatcher | flat siblings `more_distributions_univariate.cpp` (univariate families) and `more_distributions_multivariate.cpp` (multinomial, bivariate normal, family relations) + existing hidden declarations in `workbenches/discrete_probability/internal.hpp`; `more_distributions.cpp` keeps helpers and dispatcher | complete |
| `src/analysis/transforms/transforms.cpp` | Laplace/Fourier transform workbench topics | flat siblings `transforms_inverse_laplace.cpp` (inverse Laplace + rational decomposition), `transforms_laplace_properties.cpp` (derivative theorem, IVP, step/shift/forcing/impulse), `transforms_fourier.cpp` (convolution + Fourier) + existing hidden declarations in `workbenches/internal.hpp`; `transforms.cpp` keeps trig normalization and forward Laplace | complete |
| `src/algebra/linear_algebra/matrix_dynamics_topics.cpp` | Linear-system, matrix-eigen, phase-portrait and critical-point workbench topics | flat siblings `matrix_dynamics_algebra.cpp` (matrix parsing/arithmetic and eigenvalue roots), `matrix_dynamics_eigen.cpp` (eigenspaces + matrixEigen), `matrix_dynamics_phase_portrait.cpp` (phasePortrait helpers/topic), `matrix_dynamics_critical_points.cpp` (criticalPoints helpers/topic) + existing hidden declarations in `workbenches/internal.hpp`; `matrix_dynamics_topics.cpp` keeps linearSystem | complete |
| `src/differential_equations/pde/pde_numeric.cpp` | Numerical PDE solvers and topic workbenches | flat siblings `pde_numeric_explicit.cpp` (leapfrog wave 1D/2D, method of lines, Poisson FD), `pde_numeric_topics.cpp` (series helpers + numeric PDE topic wrappers); `pde_numeric.cpp` keeps Thomas solver, Crank–Nicolson and ADI heat solvers; public declarations stay in `pde_numeric.hpp` | complete |

Files reviewed and deliberately left intact:

- `app/lib/app/shell/navigation/navigation.dart` is a coherent drawer/route
  table; further splitting would separate entries from the routes they point
  at.
- `core/calc_kernel/src/probability_statistics/discrete_probability/plugin.cpp`
  (1,655 lines): one `DiscreteProbabilityPlugin` class defines its handlers
  inline; splitting would require restructuring the class or adding a friend
  handler API, which is a medium-risk structural change rather than a verbatim
  move.
- `core/src/differential_equations/ode/linear_systems.cpp` (2,008 lines): all
  matrix types, exact/irrational/complex fundamental-matrix helpers and topic
  handlers share one anonymous namespace; exposing that helper surface across
  files would change linkage and require a broad internal header.
- `core/src/differential_equations/pde/pde_input.cpp` (2,010 lines): one
  parsing pipeline shares anonymous-namespace structs and helpers with a
  single public entry point (`solvePDE`); splitting would expose parsing
  internals and change linkage.
- `core/src/differential_equations/numerical/ode_numeric.cpp` (1,830 lines):
  the DOPRI5/BDF2/Radau/DOP853 integrators share 17 anonymous-namespace
  helpers and state; only small independent wrappers (`denseSolve`,
  `integrateSymbolicRhs`, `symbolicRhsResidual`) could be moved without
  changing linkage, which would be a micro-split leaving the engine file
  oversized.
- `app/lib/src/features/settings/pages/settings_page.dart` (1,613 lines): one
  stateful page owns section builders and private widgets through `AppSettings`
  callbacks and shared state; extracting sections requires new widget/state
  boundaries and full Flutter widget/golden verification.
- `app/lib/src/features/notebook/pages/notebook_page.dart` (1,453 lines): one
  stateful page owns controllers, timers, undo state and private inspector
  widgets; splitting requires reshaping private state ownership.
- `app/lib/src/engine/native_engine.dart` (1,495 lines): one `NativeEngine`
  FFI/isolate bridge class with thin typed API wrappers; this is a single
  responsibility, and splitting would fragment its public API class.
- `app/lib/src/features/scanner/board/board_page.dart` (1,159 lines): a
  `part of 'board.dart'` library file containing one private board state class
  for gestures and recognition; `board_ink.dart` and `board_store.dart`
  already isolate ink rendering and persistence, and further splitting would
  disturb the part-library/private-state boundary.

The earlier decision to keep `topic_catalog.dart` and `result_view.dart`
unified was overridden with owner approval on 2026-12-26; the catalogue
duplicate-key and key-order guarantee now lives in
`app/test/topic_catalog_integrity_test.dart`.

## Dart domain map

`app/lib` is a vertical-slice tree. Each domain owns its pages and data;
`home_screen.dart`/`page_factory.dart`/`page_ids.dart` map navigation entries
to those pages, and `src/shared/catalog/topic_catalog.dart` aggregates the
domain part maps in original order; `app/test/topic_catalog_integrity_test.dart`
guards that the part lengths sum to `kTopicCatalog.length` (no duplicate keys)
and that flattened key order matches the baseline. Adding a domain means adding
its `src/domains/<domain>/` slice, a navigation arm, and any new catalog part
map in that aggregation list, not another dispatcher inside the catalog.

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

---
name: infinit-skills
description: Work on the infinit repository (C++17 exact ODE/calculus engine + Flutter app + on-device math scanner). Use when changing ODE classification or solving — including the fixed first-order/higher-order detection order, «تشخیص نوع معادله دیفرانسیل», separable/exact/linear/Bernoulli/Cauchy-Euler — the expression AST or simplifier, calculus/topics, the JSON C ABI, the scanner pipeline or its Android-only Camera2 camera, Flutter pages or navigation, i18n, the hosted study library, golden tests, audit guards, version/artifact consistency, or release packaging. Also use when planning the next milestone, deciding what to work on next, or checking the definition of done. Contains the architecture contract, the non-negotiable algorithmic rules, the scanner/camera design and measured accuracy, and the build/test commands.
---

# infinit — engineering skill

This file is the single entry point for the project: the architecture, which
parts are contracts, how to test, and which mistakes were already made and
fixed. Read it before touching the engine. Keep these docs concise and
categorized; do not make sudden structural changes.

How to read it:

- sections 1–3 for the project picture and invariants before changing behavior.
- section 5 for build/test/release commands and gates.
- section 8 for hard rules; `references/` for area-specific detail.

The reference material next to this file:

- `references/scanner-contract.md` — scanner/camera contracts, measured
  accuracy, build gating and tests.
- `references/assistant-lessons.md` — assistant harness, model hub, global
  assistant and offline docs casebook (problem -> root cause -> guardrail).
- `references/language/SKILL.md` — standard polite Persian using «را» and
  plain English for UI copy and release notes.
- `references/math/SKILL.md` — math output contract for the app's
  `flutter_math_fork` renderer; `symbols.md` and `flutter-integration.md` sit
  beside it.
- `references/refactoring-rules.md` — file-length rules: 500 lines triggers a
  review, 800 a high-priority one; neither is an automatic split. Read it
  before any large-file refactor; section 2.1 applies it to this repo.

Read the matching reference before starting work that touches it. The durable
solver rules for campaign tasks are in section 3.10–3.12.

---

## 0. Verification baseline and policy

Oracle independence, domain tolerances, Exact-First refusal soundness
(`closed_form = false`, stable codes like `ode.f16`) and performance-reporting
rules live in `docs/verification/policy.md`.

- **Baseline first.** Run the full suite before starting and keep its measured
  output locally (under the git-ignored `reports/` directory). Never delete,
  skip, weaken or special-case a test to make a change pass.

---

## 1. What the product is

infinit is an exact-math workbench:

- a native **C++17** engine (`core/`) that parses, classifies, solves and
  verifies ODEs, calculus, series, Laplace, linear algebra, systems, numerical
  methods, PDE/Fourier and application topics;
- a **Flutter** UI (`app/`) that only sends JSON and renders the result;
- an **on-device scanner** (`scanner/`) compiled into the same library: photo or
  handwriting in, an expression out, with an in-app Camera2 camera on Android
  only (desktop scans come from photos, the handwriting board or typing). An
  INT8 ONNX encoder/decoder is the only recognizer — there is no classical
  fallback — and the weights are staged at build time, not committed;
- a **Python/SymPy oracle** (`python/`) used for tests and independent
  verification. It is never shipped in the APK.

Three design constraints drive everything:

1. **Exactness first.** A closed form is only reported when it verifies. An
   honest named refusal beats a plausible wrong answer.
2. **No heavy interpreter on device.** No Python, no SymPy, no Chaquopy in the
   app. All answers come from `libodecore`.
3. **Transparency.** Steps, checks, warnings and assumptions are produced in
   the core, not reconstructed in the UI.

---

## 2. Repository map

```
core/
  include/odecore.h        public C ABI (stable; includes internal headers by domain path)
  src/README.md            domain map of the C++ tree
  src/foundation/          expression/AST/parser/poly, model (solver.hpp), numeric, presentation (LaTeX/i18n/step hints/topic request)
  src/algebra/linear_algebra/  symbolic matrices, decompositions, spectral/numeric methods
  src/analysis/            calculus (differentiation/integration/limits/apps/topics), special_functions, transforms
  src/differential_equations/  ode, pde, boundary_value, dynamical_systems, workbenches
  src/geometry/            plane, solid, analytic, projective, differential
  src/discrete_mathematics/    engine (exact math) + workbenches
  src/probability/         engine + workbenches
  src/statistics/          workbenches (estimation, tests, multiple regression)
  src/visualization/plotting/  sampling, domains, fields, surfaces, scenes, 3D meshes + internal.hpp
  src/workbenches/         topics.cpp dispatcher, helpers, discrete_probability dispatcher/parsing
  src/api/                 api.cpp C ABI entry + JSON/request/response helpers
  test/                    native C++ regression executables (ctest)
  calc_kernel/src/README.md domain map of the calculator kernel
  calc_kernel/src/         kernel runtime + algebra/equations, calculus, trigonometry,
                           discrete_mathematics, probability_statistics, workbenches
scanner/
  src/image.cpp            stb_image decode, EXIF, 384x384 model input
  src/onnx_engine.{hpp,cpp} ONNX encoder/decoder, greedy + beam, cancellation
  src/tokenizer.{hpp,cpp}  vocab id -> UTF-8 detokeniser
  src/ink.cpp              ink strokes -> clean canvas -> the same reader
  src/scanner_api.cpp      C ABI: model load, read, ink
  tests/                   scanner tests: image, ink, api, tokenizer
  tools/                   corpus builders/runner, mfr_engine, sample makers, model fetch
  data/model_v2/           vocab + model_meta (weights staged, not committed)
python/
  infinit_engine/          SymPy oracle + verify_candidate / verify_parametric
  tests/                   oracle, cross-check, topics, i18n guard, regressions
app/
  lib/main.dart            entry point and bootstrap
  lib/app/shell/           InfinitApp, HomeScreen, page factory, shortcuts,
                           assistant wiring, navigation, command palette, header,
                           home, status bar, app state and desktop viewport
  lib/src/shared/          narrow shared core: models, catalog, widgets, charts,
                           editor, i18n, UI tokens and UX helpers
  lib/src/engine/          FFI bridge; readings run in a background isolate
  lib/src/domains/         vertical slices: calculus, differential_equations,
                           linear_algebra, geometry (pages, data, domain widgets)
  lib/src/features/        scanner (flow/board/camera/capture/lab/matrix/
                           model/processing/recognition/engine), study,
                           notebook, saved, settings, about
  lib/src/app_version.dart generated by scripts/common/gen_app_version.sh
  assets/i18n/locales.json language manifest (shipping/draft, default, order, rtl)
  assets/i18n/*.json       6 shipping catalogues, all complete
  src/shared/i18n/i18n_keys.g.dart generated I18nKeys constants from en.json
  assets/scanner/model_v2/ encoder/decoder ONNX + vocab, staged and loaded once
  (the study library is not bundled; it is hosted separately at
   https://amirx011.github.io/infinit-study/ from the public
   amirx011/infinit-study repo: 65 articles, English, LTR, stable article ids.
   The app opens the hosted page in a WebView or system browser.)
docs/
  engine/ (api, classification order, expressions, ODE method selection),
  input/guide.md, i18n/README.md, notebook/architecture.md,
  ui/design_system.md, verification/policy.md, study/library.md,
  compliance/ (license policy, third-party manifest, licences);
  skill and references under docs/skills/
scripts/                   build/test/package scripts, version bump
.github/workflows/         ci.yml, codeql.yml, sanitizers.yml (ASan/UBSan/LSan,
                           TSan, scanner and assistant suites), release.yml
                           (Flutter pinned to 3.47.8), weekly.yml
release/                   packaging inputs
```

### 2.1 Split layout
A 2026-12 behavior-preserving refactor moved the largest files behind facades;
public imports and APIs did not change.

- Flutter: the tree is grouped by vertical mathematical domain. `main.dart`
  keeps the entry point and bootstrap; `InfinitApp`, `HomeScreen`/`HomeScreenState`,
  `page_factory.dart`, `shortcuts_dialog.dart` and `assistant_scanner_wiring.dart`
  live in `app/lib/app/shell/`;
  shared models, widgets, charts, editor, i18n and UI/UX helpers live in
  `src/shared/`; the FFI bridge is `src/engine/native_engine.dart`; domain
  pages/data live in `src/domains/{calculus,differential_equations,
  linear_algebra,geometry}/`; scanner, study, notebook, saved, settings and
  about live in `src/features/`. `part` directives and test imports point at
  the new paths: `src/shared/widgets/widgets.dart`,
  `src/shared/charts/charts.dart`, `src/shared/catalog/topic_catalog.dart`,
  `src/features/scanner/flow/scan_flow.dart` and
  `src/features/scanner/board/board.dart`. `src/app_version.dart` stays in
  place because the version script and audit read it there. The shared model
  types are split under `src/shared/models/{result,plot_models,geometry,values}.dart`
  and re-exported by `models.dart`, so callers keep one import.
- `topic_catalog.dart` is the aggregation point for domain part maps
  (`*_catalog.dart`) joined with spreads in original key order.
  `app/test/topic_catalog_integrity_test.dart` mirrors the 219-key baseline and
  asserts that the sum of part lengths equals `kTopicCatalog.length`
  (duplicate-key guard) plus flattened key order, because spreads do not fail
  at analysis time; keep the aggregation order and the test in sync when
  adding a topic. `result_view.dart` is split into part files
  (`result_scopes.dart`, `result_tabs.dart`, `result_solution_plan.dart`,
  `result_specialized_answers.dart`) as private extensions on the state so
  `setState`/private access stays intact; `widgets.dart` registers them. Do not
  split `navigation.dart` further or move shell/result private state helpers
  out of their parts without a deliberate state-boundary refactor.
- `scripts/audit/check_license.sh`, `scripts/common/gen_app_version.sh` and
  `i18n_leak_allowlist.txt` contain literal paths; update them in the same
  commit as any move they scan.
- C++: `core/src` and `core/calc_kernel/src` are grouped by mathematical
  domain (stage 4c): sources live under `foundation/`, `algebra/`,
  `analysis/`, `differential_equations/`, `geometry/`, `discrete_mathematics/`,
  `probability/`, `statistics/`, `visualization/`, `workbenches/`, `api/`
  and the matching calc-kernel branches (`kernel/` for runtime). Each domain
  uses real `.cpp` translation units plus a local `internal.hpp`; includes
  are root-qualified domain paths such as
  `#include "differential_equations/ode/api.hpp"` (or the source's `.cpp`
  entry header), resolved from the `core/src` or `calc_kernel/src` include
  root. Public entry/dispatch files stay real TUs; pure-include facades
  (`calculus.cpp`, `discrete.cpp`, `geometry_3d.cpp`, `graph.cpp`, `ode.cpp`)
  were removed. Private shared declarations live in hidden `*_detail`
  namespaces (`#pragma GCC visibility push(hidden)`) so exported public
  symbols and the C ABI stay unchanged. `core/src/README.md` and
  `core/calc_kernel/src/README.md` index the domains.
- Edit the domain `.cpp` that owns the code; shared internal declarations go in
  that domain's `internal.hpp`, not in a public header. Keep implementation-only
  classes (plugin classes, `Integrator`, etc.) in their owning `.cpp` and expose
  just a hidden factory/helper declaration from `internal.hpp`; do not hoist a
  large class body into the header.
- `scripts/audit/check_sources.sh` rejects any `.inc` except
  `core/test/sweep_cases.inc`; it is part of `scripts/common/run_tests.sh`.
  CMake lists every new `.cpp` in the domain source list. In stage 4b each
  domain is an OBJECT library compiled once and linked into both static and
  shared `odecore`; scanner/ONNX definitions stay scoped to the scanner
  objects and calc-kernel include dirs to the API objects.
- Never re-create an `.inc` fragment or a pure-include facade; add a real TU
  and register it in CMake.
- The 2026-12-26 decomposition split `advanced.cpp` (flat `advanced_*.cpp`),
  `workbench_bridge.cpp` (`matrix_exact.cpp`, `system_solver.cpp`,
  `advanced_linalg_bridge.cpp`), `higher_order.cpp`, `pde_advanced.cpp`,
  `geometry_basic.cpp` and `bvp_advanced.cpp` into flat sibling TUs with one
  local `internal.hpp` each; public entry points and exported `libodecore.so`
  symbols are unchanged.
- Thresholds follow `references/refactoring-rules.md`: 500 lines means
  review, 800 means high-priority review, and neither forces a split. Split
  by responsibility, never to hit a line count, and never in the same patch
  as a behavior change. Large test files follow the same rule; coverage and
  regression tests survive the move.

### 2.2 Notebook

`app/lib/src/features/notebook/` is the only free-form math surface. The
separate `universal_solver_page.dart` was deleted; page ID 165 still exists and
redirects to the notebook (263), and the start-page list offers only the
notebook. Keep that redirect: 165 lives in persisted state.

- Home (index 0) is the decoupled `SolveHomePage` (`ValueKey('solve-home')`),
  not the notebook; it solves inline and offers Open in Notebook. The Notebook
  destination uses `ValueKey('notebook')` over the live workspace, and Scan and
  Handwrite live in the notebook overflow menu. There is no footer or
  discovery row below the cells. `_homeNotebook`/`_page` requires `engine`,
  `engineError` and `store`; `page_factory.dart` must pass them at both call
  sites. Any home/notebook change updates `widget_test.dart`, `solve_home_test.dart`,
  `navigation_history_test.dart`, the accessibility tests and all home goldens.

- `model/notebook_document.dart` owns cells, sources, outputs and the schema.
  It has no Flutter dependency and is the unit of save/export later.
- `model/notebook_session.dart` owns executed definitions (`a := 2`,
  `f(x) := body`), the environment digest/version, the monotonic execution
  counter and history. The kernel only ever receives the snapshot as `env`;
  never concatenate cells to build an environment.
- `controller/notebook_controller.dart` owns execution order, stale marking,
  Run all (restart then document order), restart, clear and delete/undo.
  A cell runs when the reader runs it; a definition reaches every cell executed
  after it, regardless of page position. Re-running a definition bumps the
  stamp and marks dependants stale. Deleting a definition cell removes its
  commits and offers Undo.
- `data/kernel_client.dart` is the single kernel doorway. It keeps the
  strict-exact → explicit-numeric retry, and it routes two non-document forms:
  a bare differential equation to the same library's ODE entry (the algebra
  entry treats `y'` as a symbol and can return a wrong root set) and a bare
  matrix literal or `det(<matrix literal>)` to `linalg_det` (the universal
  kernel's `det` omits the elimination steps). Both are projected into
  `KernelResult`.
- `model/kernel_result.dart` keeps the full kernel contract (`solution_set`,
  `finite_solutions*`, `next_actions`, `action`, `kind`, `type_id`,
  `steps[].rule_id`). Do not project it onto `SolveResult`; that projection
  drops the set form and the rule ids.
- Guided workbenches keep `SolveResult` and their own pages. Do not add a
  second free-form surface, and do not give the notebook a Python interpreter;
  all math stays in `calc_kernel`.
- `data/notebook_store.dart` owns persistence: autosave plus a named saved list
  in one JSON envelope (`infinit.notebook-store/1`). Desktop uses
  `$XDG_CONFIG_HOME/infinit/notebooks.json` or `%APPDATA%\\infinit\\notebooks.json`;
  Android reuses the `ir.infinit/settings` channel. Exported documents are
  `infinit.notebook/1`; import rejects any other schema. Tests inject
  `MemoryNotebookStorage`, so never write to the reader's disk from a test.
  Persisted titles that are just a localized default (`ui.notebook_untitled`)
  must be rendered through `L10n.localizedPlaceholder`, never raw, and new
  saves store an empty language-neutral name: an older session may have saved
  the label in another language or wording, and switching locale must not
  leave mixed-language titles on the page. Legacy defaults live in
  `legacy_i18n_placeholders.dart`.
- Workspace save/autosave is snapshot- and epoch-aware: an explicit save
  captures the written document and `documentEpoch` before awaiting storage;
  `markSaved(..., epoch:)` clears dirty/autosave only when the epoch still
  matches and `_lastSnapshot` becomes the written snapshot. Edits typed during
  the await stay dirty, a failed autosave retries on the next edit, and
  New/Open/Import bumps the epoch so an earlier save cannot rebind the new
  notebook's saved id/name. A save token also prevents an old write from
  clearing a newer document's dirty state.
- `NotebookStore.import` validates every cell as a map with unique non-empty
  string ids and numeric revision/stamp/execution fields, throwing
  `NotebookFormatException` instead of leaking `TypeError`. Loading/import
  repairs missing/duplicate ids and bad revision/stamp values (`fromJson`
  defaults to safe values), `reset()`/`replaceDocument` turn cells saved while
  running/queued back to idle, and `NativeKernelClient._matrixText` normalizes
  bracket/comma/newline row boundaries to `;` before stripping brackets.
- `data/notebook_export.dart` writes a self-contained HTML report with print
  styles; PDF comes from the browser's print dialog, not from a new package.
  MathJax is a CDN enhancement, so the LaTeX source must stay readable offline.
- `widgets/notebook_markdown.dart` renders the markdown subset; markdown cells
  never execute and never contribute definitions. Do not route them through
  `KernelClient`.
- Staleness is precise: an executed cell stores the fingerprint of every name
  it read, including names reached through variable and function bodies.
  `Out[n]` resolves from execution history before the kernel sees the source;
  a missing or empty reference is a cell error. Documents without the
  dependency map fall back to the environment stamp.
- Dependants' auto-run remains deferred; running the stale cell stays explicit.
- Statelessness was measured, not assumed: the session stays stateless (`env` on
  every request) and no C++ session object or new C ABI entry exists.
  `expandSessionEnv` compiles variable regexes lazily so a large session does
  not tax every call. The ODE workbench entry accepts the same optional `env`
  in its existing request JSON and shares `calc_kernel::expandSessionEnvJson`;
  a malformed env is `bad_environment`. Keep new workbench paths env-aware
  rather than adding a stateful handle.

The design and its research citations are in `docs/notebook/architecture.md`.

### 2.3 Adaptive shell and responsive layout

`app/lib/src/shared/ui/breakpoints.dart` is the single width table:
compact `<600 dp` (bottom `NavigationBar`, key `nav-bottom`), medium
`600–1023` (`NavigationRail`, key `nav-rail`), expanded `>=1024`
(collapsible desktop sidebar, key `nav-side`) and ultra `>=1360`; inside the
shell the workbench docks its graph pane once body width reaches
`OdeBreakpoints.workbenchSplit` (900 dp, so 1280+ desktops split and 1024/1100
stay stacked). The old drawer/hamburger navigation is retired. The shell has
four destinations (`Home`, `Tools`, `Notebook`, `Library`); Settings and
About stay reachable from the header and sidebar.

- Derive the shell tier from `LayoutBuilder` constraints, not
  `MediaQuery.sizeOf(context).width`. Surface overrides and `DesktopViewport`
  can leave `MediaQuery` stale relative to the laid-out box; record the
  sidebar flag from the layout pass so header collapse and `Ctrl+B` use the
  same breakpoint decision as the sidebar itself.
- `DesktopViewport` is retained as a standalone component with its own
  `desktop_viewport_test.dart`, but its shell wiring and Settings toggle were
  removed. `AppSettings.desktopMode` is stored for compatibility only
  and has no layout effect; the shell always uses the native responsive
  breakpoints. Do not reintroduce `desktop-zoom-bar` or
  `desktop-viewport-transform` into ordinary app tests.
- `_ToolsPage` (`tools-page`) keeps a locked top-to-bottom IA: fuzzy search
  (`tools-search`) -> Frequently Used (`tools-frequently-used`) -> seven
  horizontal branch chips (`calculus`, `de`, `linalg`, `geometry`, `discrete`,
  `probability`, `visual3d`, keyed `tools-branch-<id>`) -> branch blurb ->
  collapsible accordion subgroups (`tools-group-<path>`, first subgroup open,
  independent toggles, branch body keyed `tools-body-<id>`) -> responsive card
  grid (`tools-link-grid`, cards `tools-link-*`). Branch coverage must equal
  the nav tree exactly once; the 3D workbenches are split out of Geometry into
  `visual3d`. Branch chips scroll horizontally, so widget tests need
  `ensureVisible` before tapping off-screen chips. Search overrides the
  accordions with one flat grid so matches in collapsed groups surface, and
  the selected branch is held by `HomeScreenState` across tool/Back. Search
  results use nav-tree labels (`Wronskian`, `Laplace transform`, ...), not
  page titles; the 3D entries are `Implicit 3D surfaces`, `Space curve` and
  `Parametric surface`. `geom_conic_properties` and `geom_riemann_metric` live
  under Geometry, not Probability & statistics.
- `TwoPaneWorkbench` stacks below `OdeBreakpoints.workbenchSplit` (900 dp body
  width) and splits 52/48 at that threshold with
  `ValueKey('two-pane-divider')`; the shell must compute the same body width
  (viewport - sidebar - rail - 2*gutter) for `workbench-wide-body`. The docked
  right pane is a full-height tight slot wrapped in `PlotPaneScope`; `PlotCard`
  / `MathPlot` stretch their canvas when the scope is present and height is
  tight, leaving legend/caption natural. Multi-figure topic plots wrap their
  stack in a bounded `SingleChildScrollView` so the docked slot never
  overflows; the placeholder mirrors that full height and stays geometry-stable
  across solve. RTL keeps the input on the
  start side (right). Pane tests should compare pane boxes, not `TextField`
  label text: the input decoration adds internal top/start padding that a
  sibling result `Text` does not have.
- Quick Solve auto-focuses the active 2D/Text input after the first frame only
  when `!_isMobilePlatform`; tests for desktop focus must override
  `debugDefaultTargetPlatformOverride = TargetPlatform.linux` (flutter test
  defaults to Android) and reset it, while mobile must open unfocused.
- The sidebar Pinned section mirrors favorite inputs and module favorites, so
  `find.text(...)` for a favorite or module label can match both the sidebar
  and the Library/home card. Scope assertions to `SavedPage` or the sidebar
  key instead of using a global text finder.
- Shell tests live in `navigation_test.dart`, `navigation_history_test.dart`,
  `widget_test.dart`, `system_icon_test.dart`, `two_pane_test.dart`,
  `nonmath_graphics_test.dart`, `narrow_layout_test.dart` and
  `ux_matrix_test.dart`. The matrix goldens intentionally show bottom nav on
  phones, the rail on tablets and the sidebar at the 1280 dp desktop size.

### 2.4 Quick Solve Home, mobile editor and notebook toolbar

Home (index 0) is the decoupled `SolveHomePage` (`solve-home`) in
`app/lib/app/shell/home.dart`; it does not embed the notebook. The Notebook
destination (`NotebookPage`, key `notebook`) is the shared free-form workspace
(`_notebookWorkspace`) opened by the Notebook tab and by Home's Open in
Notebook handoff.

- **Quick Solve centerpiece.** The hero (`solve-2d-input`/`solve-text-input`,
  persisted `solve-mode-2d`/`solve-mode-text`) solves inline into
  `home-result` and shows `home-open-notebook` plus `home-explain-assistant`.
  Its non-modal inline syntax hint (`solve-syntax-hint`) shows tested inputs
  (`y' = y`, `integral(x^2, x)`, `lim(sin(x)/x, x->0)`); all four
  `solve-example-0..3` chips must solve to real engine results.
  The hero/result column is centered and capped at 900 dp up to the 1024 dp
  breakpoint, then grows with the window (80% of viewport width, max 1560 dp)
  and scales its padding/editor type on wide fullscreen desktops; the focused
  2D caret blinks. Desktop shows the `Ctrl+Enter` hint; compact (`< 600 dp`) docks the
  three-tab `MathKeyboard` (`math-keyboard`) only while the 2D editor owns
  focus, with `keyboard_hide`/`math-keyboard-dismiss` and outside-tap
  dismissal. Actions `solve-action-scan`/`solve-action-handwrite`/
  `solve-action-notebook` and examples `solve-example-0..3` are visible; each
  example keeps a 48 dp tap target around a compact pill (`solve-example-visual`
  under 34 dp tall). Wrap children must hug their label: a bare `SizedBox` +
  `Center` stretches to the wrap width and puts every pill on its own row; use
  `Center(widthFactor: 1, ...)`. Bare matrix literals route through
  `NativeKernelClient.matrixLiteralPayload` to `linalg_det`. Compact solves
  auto-scroll the result section into view. `_ContinuityStrip` appears only
  with pinned tools or saved problems (`home-continuity`, `home-pin-$page`,
  `home-saved-$page-$at`). Seven domain cards (`home-areas`, `home-area-$i`)
  mirror `_toolsBranches` 1:1 in Tools order with 1/2/3/4 balanced columns.
- **2D caret:** an empty focused root slot used to paint the caret inside a
  bordered rounded box, which looked like a stray placeholder. Empty slots now
  render only `_Caret` (2 dp wide, `fontSize * 1.1` high, same as text slots)
  with the `math-editor-caret` opacity blink; unfocused empty slots are plain
  text-width spacers. `solve_home_test.dart` locks caret geometry and opacity.
- Clearing text mode then returning to 2D clears the old 2D tree instead of
  resurrecting the stale expression (`_applyMode(true)` must handle empty
  `text`). Quick Solve cancellation clears busy/result silently; timeout and
  other failures go through `engineFailureMessage` so no raw `cancelled` or
  untranslated timeout message reaches the banner.
- Former Home footer affordances live in their own destinations and menus:
  saved problems and favorite modules (with Assistant and Study library
  actions) in Library (`SavedPage`, `saved`); pinned/favorite tools in the
  sidebar Pinned section and the Tools hub Frequently Used strip; the seven
  area branches (including `visual3d`) in the Tools hub
  (`tools-branch-<id>`, link cards `tools-link-<page>` inside
  `tools-link-grid`). Numerical methods stay reachable through Tools
  branches/search.
- Scan and Handwrite live on Home and in the notebook overflow menu
  (`notebook-overflow`, wired through optional `NotebookPage.onScan` /
  `onHandwrite` callbacks). A confirmed reading appends a cell through
  `NotebookWorkspace.appendSeed` when already on Notebook, otherwise it opens
  `kNotebookPage` with the reading as seed.
- Input mode is persisted in `AppSettings.inputMode` (`2d` / `text`,
  `inputModeFor(compact:)`): 2D is the default on every screen size and text
  stays opt-in; readers switch either from the Quick Solve toggle or Settings
  (`input-mode-2d` / `input-mode-text`).
  Notebook cells, matrix editors and the scanner keep plain text as their
  default; each cell toggles an inline 2D `MathEditorView` with the
  `ui.editor_2d` / `ui.editor_text` tooltip. Smart-caret templates insert
  `sin(|)`/`diff(|, x)` with the caret in the slot and `sqrt(2)` focuses the
  radicand.
- `NotebookPage`'s sticky tonal toolbar groups `+ Math` / `+ Note`
  (`notebook-add-math`/`notebook-add-note`) with Run all and a Variables pill
  carrying a live definition count (`notebook-variables`), plus the File menu
  (`ui.notebook_file`) and overflow menu (`notebook-overflow`, tooltip
  `ui.notebook_more`) with Scan, Handwrite (when callbacks are supplied),
  Markdown, Restart, Undo, Clear outputs and History. Cell outputs and results
  expose Copy/Explain quick actions (`notebook-copy-output`,
  `notebook-result-copy`, `notebook-result-explain`). The Inspector/Variables
  rail uses `OdeBreakpoints.inspectorWidth(width)`.
- Flutter 3.50.3 test binding ignores `TestWidgetsFlutterBinding.setSurfaceSize`
  when `view != implicitView`, leaving MediaQuery at 800x600.  Size viewport
  tests with `tester.view.physicalSize = ...`, `tester.view.devicePixelRatio = 1`
  and `addTearDown(tester.view.resetPhysicalSize/resetDevicePixelRatio)`.
- Every shipping catalogue is complete and carries no English sentences.
  `test_i18n_guard.py` L1c and `report.py --check` fail on any English
  sentence left in a non-English catalogue; proper names, single-word
  same-spelling labels, formulas and identifier lists are not prose. Translate
  the value in all shipping catalogues; there is no fallback baseline or gap
  list to edit.

### 2.5 Result hierarchy, pinned Assistant and four-section Settings

The result surface is collapsed, the Assistant composer is pinned and Settings
has four focused sections (including Assistant). The presentation contract lives in
`result_view.dart`, `result_answer_card.dart`, `two_pane.dart`,
`assistant_page.dart`, `assistant_model_settings_sheet.dart`,
`global_assistant_host.dart` and `settings_page.dart`.

- `ResultView` leads with the answer card, a single method badge and two
  visible actions (Explain with Assistant, Send to notebook); the overflow
  menu (`result-more-actions`, tooltip `ui.more_actions`) holds Copy answer,
  Copy LaTeX, Save/Remove bookmark and Edit input. The answer card paints a
  start accent rule and a tinted header band (`result-answer-header`) with
  top-trailing quick actions `result-copy-answer` and `result-bookmark`.
  Result tabs are a pilled, horizontally scrolling strip. Steps is the default
  segment; `Plot`, `Verification` (checks plus warnings and assumptions) and
  `Families` appear only when they have content. Tests asserting check
  sentences must open the `Verification` segment; tests looking for the plot
  must open `Plot`. `Expand all` lives inline in the Steps header when there
  are at least two steps. `StepCard` shows a numbered badge (no decorative
  timeline lines crossing numbers/content), a 48 dp header with `expanded`
  semantics and an `AnimatedSize` body built only while expanded.
- `TwoPaneWorkbench` accepts an optional `plot`. Once the workbench body reaches
  `OdeBreakpoints.workbenchSplit` (900 dp) and a plot is present, the left 52%
  holds input and result while the right 48% docks the plot; the result is
  wrapped in `ResultPlotPaneScope(docked: true)`, which suppresses the Plot
  segment. Below 900 dp the panes stack, the plot stays in the result and the
  Plot segment remains. Every workbench passes both `visual` and `plot`; keep
  them in sync when adding a workbench.
- `AssistantPage` keeps its message list in an `Expanded(ListView)` above a
  pinned composer that respects `viewInsets.bottom`/`SafeArea`; unbounded
  hosts keep the stacked children. The composer has an inline
  `assistant-model-picker` MenuAnchor (installed choices, load/unload, missing
  file notice, Manage models) that persists selection and never auto-loads on
  mount. Settings' Assistant section opens
  `showAssistantModelSettingsSheet` (key `assistant-model-settings-sheet`,
  opened by `settings-assistant-model-settings`): enable/floating switches,
  active model + Manage models, and the collapsed
  `assistant-model-advanced` expansion holding worker threads, context window
  and Hugging Face host/token (`settings-hf-host`, `settings-hf-token`).
- `GlobalAssistantHost` docks a 400 dp side panel at `>=1280`
  (`OdeBreakpoints.assistantDock`, `global-assistant-panel`, separated by a
  1 px divider); between 1024 and
  1279 it opens as a modal overlay side sheet (`global-assistant-barrier`,
  max 480 dp) that leaves the workspace width untouched. Below 1024 the shell
  adds a compact floating trigger (`global-assistant-fab`: 42 dp visual circle
  inside a 48 dp tap target, inset by the bottom safe padding) and the header
  carries `header-assistant-toggle` on all tiers whenever the assistant is
  enabled, wired through `AssistantHostScope`; the floating-button setting
  gates only the compact FAB. The FAB is dynamic: absent
  while the assistant is open or on its page, when `hideFloatingButton` is set
  (the hosted Study library route and while Home's docked 2D `MathKeyboard` is
  visible), while the soft keyboard is up (`viewInsets.bottom > 0`), and while
  any page scroll is active (returns ~550 ms after settling); scrollable pages
  reserve 88 dp bottom padding when it can appear. Do not regress this to a
  56 dp Material `FloatingActionButton` or leave it mounted on Study. When
  local assistant is disabled, `AssistantPage` shows
  `assistant-disabled-banner` with `assistant-enable` and
  `assistant-model-settings`; the separate header settings button is hidden
  while that banner owns the entry. The Settings Assistant section exposes the
  same enable/floating switches plus model settings and Manage models buttons.
- Settings has exactly four sections: Appearance & Language (eight palette
  swatches `palette-option-<id>`, six locales, text/formula scale, Persian
  digits when `fa`, `settings-high-contrast` and `settings-reduce-motion`
  switches), Math Preferences (2D/Text input mode, angle unit
  `angle-unit-deg`/`angle-unit-rad`, decimal precision, `settings-copy-latex`
  switch), Assistant (`settings-assistant-enabled`,
  `settings-assistant-floating`, `settings-assistant-model-settings`,
  `settings-assistant-manage-models`) and Data & About (favorites, image
  cache, preferences JSON export/import, scan capture, version, About entry
  `settings-about` pushing `AboutPage`, licences, restore defaults). Retired
  toggles (`compact`, `haptics`, `restoreSession`, `showSteps`, `showChecks`,
  `showGraphs`, `showTheory`, `startPage`, desktop mode and legacy LLM
  fields) were removed from the UI only; their stored `AppSettings` fields
  and safe defaults remain for migration.
- `AppSettings.angleUnit` (`deg`/`rad`) is presentation-only and formats
  oblique trajectory angles; `exportPreferences()`/`importPreferences()`
  round-trip the preferences JSON. Import is validate-then-commit:
  omitted/malformed fields keep their current values and a malformed favorite
  payload never clears the live library. Settings goldens and tests that read
  check messages must follow the segment and section contracts above.
- `ResultView`/plans trust the method reported by the engine (for an indefinite
  integral the method-specific plan wins over the generic fallback), and a
  selector/mode change clears stale results and errors.
- **Text scale:** `kTextScaleOptions = [0.9, 1.0, 1.12, 1.25]`; labels are
  `ui.small`..`ui.extra_large` = Normal / Large / Extra large / Huge across all
  six catalogues (no "Small" label). Phones (Android/iOS via
  `defaultTargetPlatform`) default to 0.9 and desktop windows to 1.0, including
  invalid/missing stored values and `resetDefaults`; legacy words `normal` →
  1.0 and `large` → 1.12 still migrate. Flutter widget tests report
  `defaultTargetPlatform` as Android, so tests asserting the desktop default
  must override the platform and reset it, and apps/goldens rely on explicit
  `uxSettings(textScale: 1)` where the pixel size matters. On compact widths
  Settings suppresses its redundant top intro card; Notebook's `PageTitle`
  uses `compactSubtitle: true` so the document name survives the compact shell.

### 2.6 Workbench, chart, QA, interaction and chrome contracts

- **Design tokens:** `OdeBorder.hairline = 1` is the default stroke for
  cards, fields, dialogs, dividers, chips, menus and tooltips;
  `OdeBorder.focusRing = 1.6` is the keyboard accent ring; `OdeRadius.field =
  16` is the input radius. `OdeType` is the closed type scale (`micro 11`,
  `caption 12`, `label 13`, `body 14`, `title 15.5`, `titleLarge 19`,
  `headline 25`); theme text roles and any needed `fontSize` override use it
  instead of one-off numbers. The eight palettes (`indigo`, `catppuccin`,
  `dracula`, `nord`, `gruvbox`, `tokyo_night`, `paper`, `frost`) keep their
  native `OdePaletteSurfaces` hierarchy and WCAG-AA contrast. Every text,
  muted, accent, accent-alt, status and error role is checked on all six
  surfaces and own soft tint, and high-contrast mode may only raise contrast
  (`contrast_test.dart` enforces monotonicity). The off-state switch outline
  is lifted toward the ink colour so it stays visible on dark card surfaces.
- **Shared tap surface:** `OdeTapSurface` lives in
  `src/shared/widgets/interaction.dart` as a `part of 'widgets.dart'` (new
  imports belong in `main.dart`, not part files). It provides an explicit
  click `MouseRegion`, hover overlay, inner `InkWell` keyboard activation and
  an above-content `ode-focus-ring`; `childBuilder(context, hovered, focused)`
  drives accent colours. Pass `tapKey` so existing keys stay on the actual
  `InkWell`. Sidebar rows/search, Tools branch chips/link cards, header
  buttons, command palette items, Settings tiles and Library rows/cards use
  this contract;
  `_HoverSurface` keeps the same `ode-focus-ring` key, and `_RoundIconButton`
  uses `IconButton.style.side`. Only one surface is focused at a time.
- **Chrome:** no desktop header hamburger or duplicate Settings gear (the
  sidebar owns collapse `Ctrl+B` and Settings); phones/tablets keep the header
  Settings gear on all four destinations. Desktop Assistant trigger is the
  header pill; the desktop floating FAB is gone. The old hamburger drawer is
  retired.
- **Command palette:** `_CommandPalette` is stateful; `ArrowUp`/`ArrowDown`
  move the active row (clamped), `Enter`/numpad Enter selects it (IME
  `onSubmitted` retained), Esc still closes via the dialog. Item keys are
  `command-palette-item-$i`; active/hover/focus share the accent treatment.
- **Tools & Library:** Tools branches are accordions (`tools-group-<path>`,
  `tools-branch-*`, `tools-body-<branchId>`); first subgroup starts open,
  toggling is independent, search renders a flat grid, and the shell restores
  the selected branch after opening a tool/Back. `geom_conic_properties` and
  `geom_riemann_metric` belong to Geometry. Library action cards
  (`library-action-assistant`, `library-action-study-library`) use the
  full-width responsive grid formula; About lives in Settings, not Library;
  saved typography inherits the theme (`Vazirmatn` in Persian, no forced
  `SpaceGrotesk`).
- **Two-pane & shell scroll:** `TwoPaneWorkbench` stacks below 900 body width
  and splits 52/48 at `>=900` (`OdeBreakpoints.workbenchSplit`; input/result in
  `two-pane-left-scroll`, plot in `two-pane-right-scroll`, stable
  `two-pane-plot-placeholder`). The shell
  drops its outer `ListView` at wide widths and gives the route
  `workbench-wide-body` bounded height. Direct workbench page routes must be
  registered in `_twoPaneDirectPages` (`page_factory.dart`). RTL mirrors the
  start pane.
- **Workbench forms:** use `ResponsiveFormGrid` with
  `ResponsiveFormField` (one column `<360`, two from `360`, three from `720`
  dp; `fullWidth: true` spans the row) and `ResponsiveFieldRow` for short
  rows. `LabelledField`/`MatrixInput` fill their cell (`width: null`); do not
  reintroduce hard-coded field widths in calculus/topic pages. The shared
  classes live in `app/lib/src/shared/widgets/calc_widgets.dart`.
- **Numeric and error guards:** workbenches reject non-finite bounds/points
  (`1e999`, NaN, infinity) before calling the engine, and `NativeEngine`
  recursively rejects non-finite request values with `EngineUnavailable`.
  Example chips are inert while a solve runs; stale completions are ignored
  with a run token; failed/`ok == false` results never draw a chart or plot.
  Engine and plot error keys (`plot.*`, `error.*`) must pass through
  `engineFailureMessage`/`l10n.t` on every display path, never raw dotted
  keys. Related-rates/t-test plots freeze the solved inputs/df snapshot rather
  than reading live controllers.
- **Shared math/editor contract:** `parseScalar` applies unary minus outside
  powers (`-2^2 = -4`, `-e^(1/2)` negative, right-associative `^`, signed
  exponents accepted); tangent/limit/continuity guides read the evaluated
  point with that grammar. Higher-order derivative plain/pretty formulas
  include the denominator power (`d^2/dx^2`); one-sided integral bounds
  survive `BigOpNode.toCanonical`; sum/limit bodies keep parenthesized groups;
  canonical fraction splitting must not break a parenthesized denominator;
  `MathEditorField` swaps controllers only on widget update and removes only
  its own listener. Inline plots resample after edited bounds/fullscreen
  reopen; malformed chart parameters (geometric `p` outside `(0,1]`) render a
  safe empty chart.
- **Charts:** `PlotCard`, `PlotToolbar`, `PlotActionButton`,
  `InteractivePlot`, `ZoomableDiagramCard`, `PlotLoading`,
  `showPlotFullscreen`, `responsivePlotHeight` and `fullscreenPlotHeight`
  live in `app/lib/src/shared/charts/plot_shell.dart` (part of `charts.dart`;
  new parts must be declared there). Toolbar keys are `plot-zoom-in`,
  `plot-zoom-out`, `plot-reset-view`, `plot-toggle-grid` and
  `plot-fullscreen`. `responsivePlotHeight` clamps compact to 240–280 dp and
  `>=1024` to 340–440 dp, keeping requested height in between. `MathPlot`
  stays canvas-anchored at the top-left with height `widget.height`; wrappers
  own card header/toolbar/fullscreen while `MathPlot` keeps legend/caption
  below the canvas. `MathPlotController` drives zoom/pan/grid/legend state
  (bare `MathPlot` owns an internal controller); preserve
  `resolvePlotBounds`/`resolvePlotFrame`/`plotTicks`/`plotTickText` and the
  `PlotSpec`/`PlotSeries` contract. `PlotCanvasController` shares 2.5D
  pan/zoom between inline and fullscreen; `Mesh3DViewController` shares 3D
  reset/zoom. `GraphTopologyView` must keep a single `CustomPaint` (plain
  `Text` header, no ink layers in `PlotActionButton`), and `Mesh3DView` keeps
  its conditional reset badge (absent before drag, present after, gone after
  reset). `two-pane-plot-placeholder` paints a coordinate grid
  (`two-pane-plot-placeholder-grid`) and sample curves.
- **QA matrix:** `app/test/ui_qa_matrix_test.dart` sweeps the nine
  widths `320/360/390/768/1024/1280/1360/1920/2560`, all eight palettes plus
  High Contrast (token + WCAG-AA assertions), all six locales (RTL/LTR
  direction + overflow), representative workbench/3D pages, and chart cards
  with fullscreen across themes and Persian RTL. Keep this test green when
  adding pages or chart wrappers; extend the page list with new workbenches.
- **Test gotchas:** Flutter tests default `defaultTargetPlatform` to
  `android` via `FLUTTER_TEST`; desktop-gated chrome tests must set
  `debugDefaultTargetPlatformOverride = TargetPlatform.linux` and reset it in
  tearDown. Mouse hover tests share one mouse device: only one simulated
  mouse pointer may be active at a time (remove before adding another) or
  `MouseTracker` asserts. Preserve exact selectors: `nav-side`,
  `sidebar-search`, `header-search`, `header-assistant-toggle`, `solve-home`,
  `notebook`, `tools-page`, `tools-search`, `tools-frequently-used`,
  `tools-group-*`, `tools-branch-*`, `tools-body-*`, `tools-link-grid`,
  `tools-link-*`, `command-palette-item-$i`, `section-home-*`, `saved`,
  `settings-*`, `workbench-wide-body`, `two-pane-*`, `plot-*`,
  `result-answer-header`, `result-copy-answer`, `result-bookmark`,
  `assistant-disabled-banner`, `assistant-enable`,
  `assistant-model-settings`.
- **Goldens & gates:** `design_system.png` and 24 `matrix/*.png` goldens are
  reviewed before `--update-goldens`. The Quick Solve/compact/FAB/text-scale
  pass updated all 24 matrix goldens together with the flattened
  `pageBackground` from the prior commit (its `theme_switch_test.dart` check
  was stale and now asserts a flat fill); a matrix visual change is not
  finished until all 24 goldens are regenerated and a sample reviewed. Gates
  after UI changes: `cd app && flutter analyze --no-pub` (0
  errors/warnings; local-SDK info lints remain), full
  `flutter test --no-pub` with
  `LD_LIBRARY_PATH="$PWD/../scanner/third_party/onnxruntime/lib"`, and
  `cd python && python3 -m pytest tests/test_i18n_guard.py -q` (all pass).
  Never download or push without explicit owner approval; always use
  `--no-pub`.
---

## 3. Structural invariants (do not change casually)

These are contracts. Changing one requires updating every consumer, the docs
and the tests **in the same commit**.

### 3.1 The native core owns the answer

- The UI must never compute or "correct" a solution.
- Python is an oracle only. `python/` must not be imported by the app.
- `ode_solve` is stateless; every request is independent.

### 3.2 Exact arithmetic in the symbolic path

- `Rational` is an `int64` numerator/denominator pair with overflow-checked
  arithmetic. Overflow becomes a named error, never a silent `double` or a
  wrapped integer.
- No `double` may participate in producing a symbolic answer. Doubles are
  allowed only for certificates, sampling and numeric fallbacks.
- Use the wrappers in `core/src/foundation/expression/expr.hpp`
  (`addOverflows`, `subOverflows`, `mulOverflows`), not raw
  `__builtin_*_overflow`: GCC/Clang take the builtin fast path, while MSVC and
  builds with `-DINFINIT_PORTABLE_OVERFLOW` use the exact 64-bit fallback.
  Never replace exact overflow detection with `long double`.
- Any `__int128` use must be guarded by `__SIZEOF_INT128__` with a portable
  fallback. Recent discrete workbenches cannot assume it either: number
  theory/enumerative self-checks use checked int64 arithmetic and a portable
  two-limb 128-bit product/comparison helper (`multiplyUnsigned64To128` and
  friends). Build and test the whole core, not just `expr.hpp`.

### 3.3 AST rules

- Node kinds: `Num`, `Sym`, `Add`, `Mul`, `Pow`, `Func`; plus the ODE jet
  `Deriv(y, x, n)` and the honest `Integral(f, x)` node.
- `Add`/`Mul` are flat and canonically ordered. Do not add a new node kind
  without updating printing (plain/pretty/LaTeX), substitution, differentiation
  and the numeric compiler.
- `Deriv(y, x, n)` is an independent jet variable in ODE algebra:
  `dependsOn(Deriv(y,...), "y") == false` on purpose, so coefficient
  extraction can separate derivative terms. Do not "fix" this.
- `simplify` aims at the shortest canonical form, not a full CAS. It must stay
  idempotent and must not change the mathematical value.

### 3.4 Classification order is fixed

First-order order (first match owns the label, `alsoForms` lists overlaps):

1. separable
2. exact
3. linear
4. Bernoulli
5. homogeneous
6. integrating factor
7. Riccati
8. Clairaut / Lagrange (detected before isolating `y'`, only when the equation
   is not linear in `y'`)
9. affine shift / linear substitution
10. direct quadrature

Higher order:

1. `reduction_missing_y`
2. direct integration
3. constant-coefficient homogeneous / non-homogeneous (`linear_cc`)
4. Cauchy–Euler and variable-coefficient canonical (`linear_higher`)
5. `reduction_missing_x`
6. numeric second-order fallback (labelled approximation)

`docs/engine/classification_order.md` is the human-readable copy of this contract.
Never reorder without updating both the code and that document, plus
`firstOrderForms` and the tests.

### 3.5 Result contract

`Result` (in `core/src/foundation/model/solver.hpp`) is consumed field-by-field by the app and
the tests. Important fields:

`ok`, `verified`, `typeId`, `alsoForms`, `errorCode`, `errorParams`,
`normalized`, `solution`, `isExplicit`, `explicitY`, `paramX/paramY`,
`singular`, `steps`, `checks`, `warnings`, `assumptions`, `closedForm`,
`numericOnly`, `numericRhs`, `method`, `variable`, `order`.

Rules:

- JSON field names are **add-only**. Renaming or removing one breaks the app.
- `verified` is the engine's own verdict for this result. It is not always
  `true` just because the operation succeeded: for a correct continuity answer
  "the function is discontinuous", `verified` is `false` by design.
- `checks` may be empty for some families (for example `linear_sub`), while
  `verified` is still true. Never assert `checks.size() == 1` blindly.
- Steps are built in the core with `title_key`/`note_key` and optional math.
  The UI localises them. Do not hard-code UI strings in the engine.

### 3.6 Honesty policy

- Never emit a closed form that does not pass a residual/IC check.
- If an antiderivative is not elementary, keep an `Integral(f, x)` node and set
  `closedForm = false`.
- If a Riccati equation has no elementary particular solution, return `ode.f19`
  and say so; do not invent one.
- If no family matches, return `ode.f16` (or `ode.f7` for unsupported
  variable-coefficient higher order). Named failure is a feature.

### 3.7 Verification layers

1. **Symbolic**: substitute the explicit solution and differentiate; for an
   implicit answer use the potential relation
   $u_x\,N - u_y\,M = 0$.
2. **Initial conditions**: a curve is accepted only if every condition holds
   (`explicitInitialConditionsHold`).
3. **Numeric**: `numeric.cpp` compiles the AST to RPN and samples several
   non-trivial points. This is a certificate; it must not create the answer.

Do not weaken tolerance or skip a check to make a test pass. Fix the solver or
mark the case as honestly unsupported.

Applied modelling and geometric workbenches use `numeric::integrateOde`
(DOPRI5, `rtol=1e-10`, `atol=1e-12`) with independent residual, conservation,
energy and event checks; `EventSpec` (`g`, `direction`, `terminal`, `name`)
locates extinction/peak events, and `stateAt` interpolates the reported value at
the requested time. Handle degenerate endpoints before integrating (zero
population/extinction at `t=0`, post-drain Torricelli height `0`, tractrix
`0 < y < a`, pursuit `0 < k < 1`). When eliminating parameters from an implicit
curve family, eliminate each parameter pairwise by taking the resultant of one
base equation with every other equation containing it (a parameter present in a
single equation is determined by that equation and is dropped); chaining
resultants into one equation loses constraints. `Fn("cosh"/"sinh"/"tanh"/"ln"/"abs", ...)`
is the AST form for those functions; `diff`/`evalReal` understand it, but
`Sym("cosh(...)")` is just a symbol.

Pass-3 audit rules (all covered by `core/test/test_audit_regressions.cpp`):

- **Frobenius/Volterra:** bail out of the logarithmic second solution when the
  indicial gap `m >= terms` (never read past the coefficient buffer), and check
  the residual after multiplying by `(x-x0)^2` with a truncation-scaled
  tolerance. Volterra kernels use exact `numEx(lambda)`; `Num(double)` truncates
  fractional `lambda` to an integer.
- **Transforms and PDE matchers:** a Fourier table matcher must reject any
  remaining `x` factor except the exact `x^-1` in `sinc`, preserve the step
  amplitude, and apply the `w -> -w` convention flip once. Laplace periodic
  support uses the one-period integral instead of rejecting a function that is
  periodic only after extension. Gaussian-profile matching must fold the
  completing-the-square factor `exp(c0 + a*center^2)` into the amplitude, and
  polar inputs divide `rhsSource` by the `u_rr` coefficient; nonzero rim data
  is rejected for polar Poisson/Helmholtz (`unsupported_pde_bc`) but remains
  valid for pure Laplace.
- **Numeric certificates:** do not let a `detOk = false` or `residualOk = false`
  entry state force the fallback to remain false; track `numOk` separately and
  require at least two finite samples. Bind arbitrary constants (`C1..Cn = 1`)
  before `evalReal`, never evaluate a `Deriv` node numerically, and verify the
  unsubstituted implicit ODE `ode`, not `odeOut`. For an autonomous reduction
  with `dr/ds = 0`, report the relation `r = C`.
- **Time-dependent workbenches:** take `epidemic`'s `numericValue` from the
  state integrated to the requested `t` (SEIR uses the `I` index), and verify
  harvesting collapse over a sufficiently long horizon rather than the user's
  possibly short `t`.
- **Dynamics:** a pitchfork needs `|f_p| <= tol`, continuation uses the
  requested `samples`, and each point evaluation keeps its own `ok` flag.
  Bendixson–Dulac samples interior cell centers so axis singularities such as
  `B = 1/(x*y)` never enter the range.
- **Stiff auto mode:** when DOP853 returns `step_size_underflow` or repeated
  rejections in `auto`, clear the explicit error and restart Radau from the last
  accepted state; the explicit attempt's spent step budget must be reset so the
  implicit restart can actually run.

### 3.8 i18n contract

- `app/assets/i18n/locales.json` is the language manifest: `default`, plus
  each entry's `code`, `english`, `native`, `rtl`, `order` and
  `status` (`shipping` or `draft`). All six current languages are `shipping`;
  draft entries never load or appear in the UI. App code and tests derive the
  language list from the manifest rather than hardcoding six codes.
- `en.json` is the source of truth. `python3 scripts/i18n/gen_keys.py` writes
  `app/lib/src/shared/i18n/i18n_keys.g.dart`; static Dart keys use
  `I18nKeys.<constant>` so a misspelling fails `flutter analyze`. Dynamic
  engine keys (`error.*`, `ui.type.*`, `step.*`, ...) still pass through
  `L10n.t` as strings and stay guarded by L2. `gen_keys.py --check` is part of
  `scripts/audit/check_i18n.sh`; never edit the generated file by hand.
- Placeholder-bearing keys must receive their parameter map on every `l.t`
  call (`l.t(I18nKeys.ui_order, {'order': order})`); `I18n._fill` returns the
  raw template when params are missing/empty, leaking `{order}`/`{count}` into
  rendered text. Regression tests should assert no rendered `Text` contains a
  `{...}` placeholder.
- Translation tools live in `scripts/i18n/`: `report.py` writes the git-ignored
  `reports/i18n.json` (missing/extra/placeholders/formulas/English/unused,
  `--check` for the zero-debt gate), and `fill.py` writes staging worklists
  under `reports/i18n/suggested/<code>.suggested.json` with placeholder/formula
  validation. Staging is never bundled or loaded; review assistant draft ->
  owner -> shipping catalogue. `fill.py` refuses to write under `app/assets/`.
  `check_i18n.sh` runs codegen freshness, `report.py --check`,
  `test_i18n_guard.py` and `test_i18n_tools.py`.
- All six shipping catalogues are complete and placeholder-identical; no gap
  list or English fallback baseline exists (`python/tests/test_i18n_guard.py`
  enforces zero debt). Policy and the add-language runbook live in
  `docs/i18n/README.md`. The English-sentence detector ignores formulas,
  placeholders, identifier lists and proper names/same-spelling labels; only
  two-plus-word prose containing a lowercase word and a 4+ letter word counts.
- Count-dependent values use the lightweight `{count, plural, ...}` /
  `{kind, select, ...}` subset handled by `I18n._fill` and mirrored in
  `scripts/i18n/common.py`; `other` and every required locale category
  (`ru`: one/few/many/other; other shipping locales: one/other) are enforced by
  the guard/report/fill tooling. Do not migrate to ARB/`gen_l10n` without a new
  decision.
- Retiring English fallback changes tests and goldens: tests that asserted an
  English fallback must assert the real translation, and locale-specific UX
  matrix goldens (for example `home-*-de-*.png`) must be regenerated and
  inspected, never kept by reverting a translation.
- No catalogue value may equal its own key, and `fa.json` must translate every
  English sentence (single-word labels such as `LaTeX`, `BiCGSTAB` and `GMRES`
  are allowed). Their own guard tests (L1d/L1e) fail on either anomaly.
- Persian UI copy follows standard polite Persian with «را», formal «شما» for
  prompts, and concise noun/infinitive step titles; see
  `references/language/SKILL.md`.
- The core emits text only in `en` and `fa`; other locales are UI-only.
- The hosted study library at `https://amirx011.github.io/infinit-study/` is
  deliberately **English-only, LTR and locale-independent**. Its source and
  65-article corpus live in the public `amirx011/infinit-study` repository and
  are published with GitHub Pages. The app does not bundle or stage the site;
  it loads the hosted page directly.
- The same request returns the same mathematical result in `en` and `fa`; only
  the prose changes.
- Solving is deterministic: same input, same step order, same constant naming.
- No Persian/Arabic literals in C++, Dart or Python outside the allowlist.
  `i18n_leak_allowlist.txt` is shrink-only.
- User-facing prose and formulas follow `references/language/SKILL.md` and
  `references/math/SKILL.md`; those are style contracts, not extra locale
  files.
- Every literal `"error.*"`/`"ode.*"` key and every `failCode(...)`,
  `errorCode = ...` and `EngineError(...)` code in `core/src/**/*.cpp` is
  scanned by `test_i18n_guard.py` L2. A new failure code needs its
  `error.<code>` value in all six catalogues in the same change, or reuse an
  existing code. Raw non-dotted `Check.name`/`Check.detail` strings and raw
  notes need no catalogue key; dotted `step.title.*`/`step.hint.*` strings must
  already exist.
- L2 scans the `assistant`, `scan`, `warning`, `assumption`, `cur` and
  `linalg` namespaces too, treats `ui.why.`/`cur.` as dynamic prefixes, and
  derives `step.note.<name>` from every C++ `step.title.<name>` (matching
  `noteKeyFor()`). Two `warning.*` keys are asserted only by
  `tests/test_linalg_topics.py`; a clean L2 warning list names exactly
  `warning.iterative_diverged` and `warning.power_iteration_not_converged`.


### 3.9 Scanner and camera contracts

Full contracts, measured accuracy and test gates are in
`references/scanner-contract.md`. Read it before changing the scanner or
camera. Keep the Dart scan UI guards there (validated manual entry, serialized
crop operations, board export/undo snapshots, safe drop-import cleanup and
recoverable crop failures) green in `app/test/`.

### 3.10 Non-homogeneous linear ODE method selection

`docs/engine/ode_method_selection.md` is the policy copy; `core/src/differential_equations/ode/*.cpp` with
shared declarations in `core/src/differential_equations/ode/internal.hpp` is the implementation. The required order for a linear non-homogeneous equation is:

1. Solve and show the **complementary (homogeneous) equation** first.
2. **Undetermined coefficients** when the coefficients are constant (or the
   equation is Cauchy–Euler after the standard substitution) and the forcing is
   UC-eligible: polynomials, exponentials, sines/cosines, and their sums and
   products. Apply the resonance modification `x^s`, where `s` is the
   multiplicity of the matching characteristic root, and solve the coefficient
   system exactly.
3. **Variation of parameters** when the forcing is not UC-eligible (`tan`,
   `sec`, `ln`, `1/x`, `e^x/x`, ...), or when variable coefficients come with a
   known fundamental set. Use the Wronskian formulas, including the general
   `n`-th order determinant/Cramer form. Keep a non-elementary integral as an
   `Integral` node and say so; never approximate.
4. When both apply, use a deterministic cost model (unknown coefficients after
   resonance versus Wronskian integrals) and record the threshold in
   `docs/engine/ode_method_selection.md`.
5. **Reduction of order is not the default** for non-homogeneous
   constant-coefficient equations. It is for finding a second homogeneous
   solution when one is known (variable coefficients) and for missing-`x` /
   missing-`y` forms.
6. Expose the chosen method as an **add-only** field (`method`:
   `undetermined_coefficients` or `variation_of_parameters`) so the UI can show
   a badge.
7. Substitute the final solution back into the equation. A solution that fails
   the check is not returned as final.

Regression coverage must include every branch, including resonance and
non-UC forcing.

### 3.11 Single source of truth and anomaly invariants

An anomaly is a place where the app, build, docs or data disagree with
themselves or reality. Permanent guards live in `scripts/audit/` and run from
`scripts/common/run_tests.sh`.

- **Version:** `app/pubspec.yaml` is the only source.
  `app/lib/src/app_version.dart` is generated by `scripts/common/gen_app_version.sh`;
  Settings, About, release file names and package metadata must all agree. The
  engine version is separate and labelled "Engine version". Never hard-code an
  app version in Dart. `docs/compliance/third_party_manifest.json`
  `project.baseline_app_version` must stay equal to `app/pubspec.yaml`'s
  version; bump it in the same change as any app version update.
- **License:** Apache-2.0 everywhere (`LICENSE`, README, About, package
  metadata, file headers). `NOTICE` and `THIRD_PARTY_NOTICES.md` must list every
  bundled third-party component. The four-tier compliance policy lives in
  `docs/compliance/license_policy.md` and the declarative manifest in
  `docs/compliance/third_party_manifest.json`: Tier 1 shipped code uses the
  permissive allowlist (fonts use `OFL-1.1` only under `app/assets/fonts/**`),
  dual-licensed components record their selected branch (`stb_image` /
  `stb_image_write` -> `MIT`), Tier 2 tooling is non-shipped and pinned, Tier 3
  host packages are checked at the bundle boundary, and the Tier 4 on-demand
  model catalog is metadata-only with schema/denylist enforcement and no
  bundled weights. Canonical licence texts live in
  `docs/compliance/licenses/`, Linux packages
  ship them with `LICENSE`, `NOTICE`, and `THIRD_PARTY_NOTICES.md`, and the
  font `OFL-1.1` text is registered in Flutter's `LicenseRegistry`. Run
  `bash scripts/audit/check_license.sh`, `bash scripts/audit/check_model_catalog.sh`,
  and `bash scripts/audit/check_packaging.sh` after touching any of these. For
  SBOM evidence, run
  `bash scripts/audit/generate_sbom.sh --target . --spdx /tmp/opencode/infinit.spdx.json`
  (pinned Syft 1.58.0, SHA-256 recorded in the manifest) and feed it to
  `python3 scripts/audit/check_license_policy.py --sbom /tmp/opencode/infinit.spdx.json`.
  CI runs the same gate in the `compliance` job, and releases attach
  `infinit-<version>.spdx.json`, `infinit-<version>.cdx.json`, and
  `THIRD_PARTY_NOTICES.md`. SBOM Python lock names are PEP 503-normalized;
  `generate_sbom.sh` excludes `dist/` and `release/` from source-tree scans;
  `check_license_policy.py` defaults to strict `--sbom-scope source`, and
  release validates the source SBOM before staging artifacts, then validates
  `dist/` SBOMs with `--sbom-scope artifacts` (still rejects copyleft and
  misplaced `OFL-1.1`, ignores unasserted binary/APK/JAR entries).
  Build-input and tooling downloads fail closed: `fetch_onnxruntime.sh` has no
  unverified mirror/wheel fallback, `build_windows.ps1` refuses any ONNX
  Runtime win-x64 zip whose SHA-256 differs from the manifest pin (no NuGet
  fallback), and `package_appimage.sh` pins `appimagetool` 1.9.1 by version
  and SHA-256. `check_license_policy.py` locks each ONNX checksum to its
  fetch script. Windows bundles stage `LICENSE`, `NOTICE`,
  `THIRD_PARTY_NOTICES.md` and `licenses/`; the installer carries the Apache
  license and `SHA256SUMS-windows` covers both `Setup.exe` and
  `infinit-windows-portable.zip`. PowerShell variable names are
  case-insensitive: keep the repo root as `$Root` and never reuse `$root` as a
  script-scope loop variable, or legal staging resolves against the wrong
  directory.
- **i18n:** all 6 shipping locale files stay key- and placeholder-identical
  with zero English prose sentences; no hard-coded user-facing strings; core
  text only in `en` and `fa`.
- **Artifacts:** an artifact in `release/` or `dist/` built from an older
  version is an anomaly, not a baseline. Report it; rebuild locally if needed.
- **Dead UI and doc drift:** an empty `onPressed`/`onTap`, an unreachable
  route, a TODO/placeholder in user-facing code, or a README claim the code
  does not meet is an anomaly. `check_todos.sh`, `check_docs.sh` and
  `check_routes.sh` are the guards.
- **Defensive state parsing:** `LibraryEntry.fromJson` treats a non-numeric
  `at` as 0; one malformed library row may be repaired/skipped but never nulls
  or clears the whole library. `importPreferences` validates present fields
  before mutation and keeps omitted/malformed values non-destructively.
- **Secrets:** `app/android/infinit-release.jks` and
  `app/android/key.properties` are never read, printed, copied, moved or
  committed.

Check the guards directly when working on one area:

```bash
bash scripts/audit/check_versions.sh
bash scripts/audit/check_license.sh
bash scripts/audit/check_i18n.sh
```

### 3.12 Linear algebra correctness and test invariants

Linear algebra is exact and property-tested, not spot-checked.

- Enumerate the 32 workbenches from the code and the UI; the README list can
  lag.
- Test with mathematical identities, not just SymPy text equality:
  `det(AB)=det(A)det(B)`, `A·A⁻¹=I`, `rank+nullity=n`, `Av=λv`, `PDP⁻¹=A`,
  LU/QR reproduce `A`, `Ax=b` holds for the reported solution, and RREF matches
  an independent implementation.
- Cover zero/identity/1×1/non-square/singular/defective/repeated-eigenvalue
  cases, rational and negative entries, and sizes 1–6.
- Exact arithmetic must not overflow silently. Test near `2^31`, `2^63` and
  beyond; either use checked big integers or return a loud error. Never let a
  value wrap.
- Replay the row operations in the steps and check every intermediate matrix.
- Matrix input is parsed by the native engine; the Flutter cell grid is only a
  front end. Home examples carry `matrix` as one string on the way in, but the
  workbench splits it into cells.
- The advanced layer (`advanced_linear.hpp`, public; `advanced_linear_detail.hpp`,
  private; `advanced_*.cpp`) covers complex/Hermitian QR, Cholesky and
  eigendecomposition, Schur/polar/QZ/Jordan forms, Bunch–Kaufman LDLT, IC(0)/
  ILU(0)-preconditioned sparse solves, Lanczos/Arnoldi, randomized SVD,
  Tikhonov/TSVD, Sylvester/Riccati and principal matrix square root/logarithm.
  Every tolerance scales with the matrix/vector norms (never a fixed absolute
  epsilon), every output is guarded by `std::isfinite`, and every workbench
  topic emits `addCheck(...)` certificates through `syncVerified`. Principal
  `matrix_sqrt`/`matrix_log` reject non-positive/negative-real branch cuts with
  `linalg_matrix_*_branch_cut` diagnostics instead of guessing a branch.
- The advanced calc-kernel actions are registered in `action_registry.hpp`,
  accepted by `knownFunctions()` in `human_parser.cpp`, dispatched in
  `workbench_bridge.cpp`, and return structured nested `irList` factors. Keep
  complex inputs on `linalg_adv::parseComplexMatrix` (`i`/`j` accepted; `;`
  rows, `,` entries) rather than the real-only parser. Regression blocks:
  `core/test/test_linear.cpp` (`testAdvancedLinearAlgebraRoadmap`) and
  `core/calc_kernel/test/test_main.cpp` (`ADV-LA-001`).
- Complex eigen-trace certificates sum each complex root as
  `2 * mult * Re(lambda)` and each real root as `mult * Re(lambda)`, requiring
  at least one complex pair; never special-case zero trace. For repeated
  complex roots compute the geometric multiplicity as the complex nullspace
  dimension of `A - lambda I` and flag `defective` when `geom < mult`.

### 3.13 Boundary value problems and Sturm–Liouville

- `bvp_two_point` solves `-y'' + p y' + q y = f` on the full grid
  `y_0..y_N` with `alpha_i y + beta_i y' = gamma_i` (`alpha1/beta1/gamma1`,
  `alpha2/beta2/gamma2`; legacy `alpha`/`beta` are Dirichlet values). Robin and
  Neumann endpoints eliminate a ghost point with second-order accuracy while
  keeping the tridiagonal Thomas system `n=N+1`; reject
  `alpha_i=beta_i=0` with `bad_boundary_conditions`. Keep the `i\tx\ty`
  functions table format: `python/bughunt/topic_hunt.py` parses it.
- `sturm_liouville` keeps Dirichlet endpoints fixed at zero and treats
  Robin/Neumann endpoints as full-grid unknowns in the symmetric generalized
  eigenproblem `A y = lambda B y`. Boundary energy is
  `c_L=-p(a) alpha1/beta1` and `c_R=+p(b) alpha2/beta2`; include it in the
  Rayleigh quotient, and when either coefficient is negative do not claim the
  `min(q/w)` lower bound — report finite/ordered eigenvalues with an honest
  detail instead. Keep the check keys
  `check.the_eigenvalues_are_positive`,
  `check.the_rayleigh_quotient_matches` and
  `check.the_eigenfunctions_are_orthogonal`.
- Advanced boundary-value topics live in
  `core/src/differential_equations/boundary_value/bvp_advanced.cpp`
  (`bvp_shooting`/`bvp_nonlinear_shooting`,
  `bvp_collocation`/`bvp_lobatto`/`bvp4c`,
  `euler_bernoulli_beam`/`beam_bvp`,
  `bvp_symbolic`/`bvp_greens_function`/`ode_greens_function`). They are
  core-only; register new `.cpp` files in `core/CMakeLists.txt` and dispatch
  aliases in `core/src/workbenches/topics.cpp`.
- `parseSecondOrder` accepts a full `y'' = f(x,y,y')` equation or an RHS
  containing `y'`; reject `y''` or higher in the RHS. `substitute` does not
  descend into `Deriv` nodes — use `substituteSubexpr` when isolating `y''` or
  transforming `Deriv(y,x,k)`. `symbolicRhsResidual` returns the evaluated
  right-hand side in its `residual` output parameter, so compare finite
  differences against it as `ypp - rhs`, not `ypp - (residual)`.
- Symbolic BVP answers use exact rationals (`numEx`) and `constCoeffBasis`
  plus an exact linear solve; never introduce floating-point constants into
  `solution`/`explicitY`. The symbolic residual and boundary conditions are
  checked symbolically with a numeric fallback only for certified zero tests.
- `bvp_occurrence`'s beam recommendation names `euler_bernoulli_beam` and keeps
  the phrase `higher-order` so `topic_hunt.py` passes.
- `bvp_greens_function` reports the piecewise Green's function itself in
  `r.solution` via `u(s-x)` and `u(x-s)` steps, not the homogeneous solution
  (which may be identically zero). `bvp_collocation` verifies the ODE with
  fourth-order central differences on `i = 2..n-3`, so an accurate Lobatto IIIa
  answer is not false-failed on coarse grids (`N = 4..8`).
- `ode_dae` accepts arbitrary `n x n` mass matrices and `f1..fn` or list `f`
  with matching `y0`/indexed initial values; its note names the actual solver
  (`adaptive Radau IIA` or `adaptive BDF1-5`), and its residual checks evaluate
  the original field programs at the endpoint.

### 3.14 Model hub (GGUF download/import) contract

- `assistant/CMakeLists.txt` verifies the local `third_party/llama.cpp` cache:
  a `.git` checkout must match the pinned commit (missing Git or a failing
  `rev-parse` is fatal); a FetchContent-extracted tarball writes
  `.infinit-llama-cpp.stamp` with version/commit/SHA-256 and later configures
  require an exact stamp match. An unstamped offline cache is accepted only by
  reading the full `CMakeLists.txt` (no 4 KB limit) and matching either
  `LLAMA_VERSION_{MAJOR,MINOR,PATCH}` or `project(... VERSION X.Y.Z)`, with a
  warning to write the stamp after verifying the SHA-256.
- `assistant/src/gguf_inspect.cpp` (C ABI `infinit_llm_inspect_gguf_json`)
  validates the header without loading weights: `GGUF` magic, version 2/3,
  `general.architecture`, `general.file_type`, `<arch>.context_length`,
  `tokenizer.chat_template`; split shards are detected from the `-00001-of-0000N`
  name (after stripping a trailing `.part`) and from `split.count`, and
  `valid:true` requires every sibling shard on disk.
- `app/assets/assistant/model_catalog.json` is the published 21-model
  catalogue ordered best to worst by a curated `quality_rank` (1..21);
  `ModelSpec.fromJson` derives quantization from the filename when the JSON
  omits it, and `kModelCatalog` + `sortModelsByQuality` keep the const mirror
  and parser output in the same order. Keep the asset, mirror and order in
  lock-step (`scripts/audit/check_model_catalog.sh`). The Hugging Face picker
  sorts files by quantization precision then size (best first).
- `ModelRegistryStore` owns installed paths, source (`catalog`/`huggingface`/
  `local`) and per-model overrides (`chatTemplateMode`, `enableToolCalling`,
  `enableThinking`, `nCtx`). `AssistantPage` loads it and still falls back to
  legacy `storage.modelFile(id)` for older widget fixtures; when
  `enableToolCalling` is false the orchestrator must stream without GBNF.
- `ModelDownloader` streams to `<id>.gguf.part`, resumes with `Range` (206
  append, 200 restart), computes SHA-256 while writing, and verifies the
  existing part hash on resume. A mismatch deletes `.part` and raises
  `assistant.err.checksum_mismatch`; invalid GGUF raises
  `assistant.err.invalid_gguf`; insufficient space raises
  `assistant.err.insufficient_disk`. Only rename `.part` to `.gguf` after both
  checks. `cancelDownload(id)` closes the in-flight client and preserves
  `.part`; the downloader must check cancellation again after the response
  stream ends and before finalization/installation, because a force-closed
  client can end the stream cleanly.
- `FfiLlmEngine` owns one long-lived worker isolate. Its receive-port listener
  must treat non-map messages (onError sends a List, onExit sends null) as
  worker exit: fail pending requests and the active token stream, clear the
  worker/loaded/context state so the next call respawns. Clear `_loaded` and
  `_ctxAddress` before a load request; wait for a `shutdown_done` ack before
  killing the isolate so `infinit_llm_destroy` frees native memory.
- The assistant harness lives in `app/lib/src/features/assistant/harness/`:
  deterministic `AssistantIntentRouter` (fastChat / contextualExplain /
  studyExplain / ownKnowledge / mathAgent), lazy `ContextPacker`, whitelist +
  validation + loop/budget `ToolGatekeeper` (max 3 calls), and
  `ThinkingBudgetFilter` (cuts off at `maxThinkTokens`, resumes with the
  closing think tag). Conceptual math questions retrieve an excerpt from the
  hosted study library (`study_library.dart` fetches
  `https://amirx011.github.io/infinit-study/` and parses `window.STUDY_DATA`,
  TeX annotations not MathML; failures fall back to an empty index); the
  harness attaches it under `[reference]` and falls back to the
  `model_knowledge` policy on a miss, naming the source honestly. General
  non-math questions use the `ownKnowledge` lane instead of entering the tool
  loop. See `references/assistant-lessons.md` for the full casebook.
- The bundled knowledge index lives at
  `app/assets/assistant/knowledge/assistant_docs.sqlite` +
  `knowledge_manifest.json`; rebuild with
  `python3 scripts/common/build_knowledge_index.py` and gate with
  `scripts/audit/check_knowledge_index.sh` (schema, counts, sha256, logical
  content digest, source rebuild). The index has 1 document
  (`INFINIT_USAGE`) and an external-content FTS5 table using BM25; study
  articles are hosted, never bundled. Android cannot open assets with SQLite C:
  `SqliteFtsStore` verifies the asset SHA-256, stages a local copy only when
  missing or the manifest `v<schema>:<sha256>` stamp changes, and opens
  `OpenMode.readOnly`. Never send raw text to `MATCH`:
  `KnowledgeQuerySanitizer` builds quoted terms with explicit `AND`/`OR`/`NOT`
  (`NEAR` -> `AND`, implicit term join -> `OR`); `CitationIntegrity` requires
  exact stored row identity and the semantic reranker is disabled by default.
- `thinking_mode` is curated per model, never inferred from the filename, and it
  must match the real GGUF template. `nemotron-3-nano-4b-q4km` is catalogued
  `none` although its template is Qwen3-style ChatML with `enable_thinking`
  defaulting to true (a `hybrid_qwen` candidate; its smoke run passes only
  because the tool schema forces `calc_eval`). `openmath-nemotron-1.5b-q4km` is
  not chat-capable at all: it answers with untagged inline reasoning even for a
  greeting, so `none` cannot filter it. Re-read the template and run a real
  smoke before changing a mode.
- Persian/English mathematical vocabulary for retrieval and routing lives in
  `app/assets/assistant/study_i18n_terms.json` and is loaded once by
  `StudyConcepts.load()` before routing; keep Persian out of Dart source
  (regex literals may use `\uXXXX` escapes) so `check_i18n.sh` stays green.
- `GlobalAssistantHost` (`src/features/assistant/widgets/global_assistant_host.dart`,
  mounted from `app/lib/app/shell/home_screen.dart` and
  `assistant_scanner_wiring.dart`) wraps the body stack and every pushed
  route (`StudyBrowserPage`, `_ModuleDirectoryPage` via `_withAssistantHost`)
  so the assistant FAB (hidden on the assistant page) opens an
  offstage-preserved panel from every page. `AssistantPage` merges its
  `contextProvider` page metadata with any seed into `[workbench_context]`;
  the shell adds curriculum article details, live `visible_result` from
  `ResultView` via `AssistantPageReadingScope`, and the last 12 notebook cells,
  cleared on navigation. Reporting happens in `ResultView.build` without
  `setState`; `contextualExplain` answers page-result questions while passive
  metadata never forces that lane. Changing shell overlays means updating
  the affected golden matrices. `InfinitApp` accepts
  `assistantStorage` so widget tests never depend on models installed on the
  developer machine.
- Mirror swap rewrites only known Hugging Face hosts (`huggingface.co`,
  `www.huggingface.co`, `hf.co`, `www.hf.co`); custom direct URLs stay
  untouched. The optional token is sent only as `Authorization: Bearer` over
  HTTPS to Hugging Face or the explicitly configured HTTPS mirror host, never
  to arbitrary direct GGUF URLs, query strings or logs. The tree API `lfs.oid`
  is `sha256:<hex>`; strip the prefix before validating. `mmproj*.gguf` files
  are filtered out.
- Provider/runtime invariants: orchestrator route budgets and
  `enableThinking`/`maxThinkTokens`/temperature overrides travel through
  `ModelProvider.stream`; `LlamaModelProvider` enforces thinking phases and
  limits. `OpenAICompatibleProvider` flushes trailing SSE data without a final
  newline and treats cancellation during a non-2xx body read as a clean
  cancellation; `CloudModelProvider` rejects calls after dispose or while
  disabled. `CoreWorkerPool.dispose` fails queued jobs, keeps dispatched job
  tokens alive until worker exit and bounds shutdown; `FfiLlmEngine` gives
  every worker session its own handshake/ports so a timed-out or exited worker
  cannot poison the next session. `AssistantEngineController.selectModel`
  invalidates an in-flight load when selection changes; `AssistantPage`
  dispatches each seed once even when a turn is busy or the controller swaps;
  the Model Manager ignores stale installed-model scans and HF fetches.
- Model import/load safety: when `minRamMb` is absent,
  `ResourceProfile.estimateMinRamMbForFileSize` (size + 25% headroom) feeds
  `evaluateLoad`. Android local import copies/validates into `.part`, swaps
  through a `.bak` backup only after validation, and updates registry
  size/path/minRamMb after installation; failed/partial imports clean only
  their `.part` copy.
- Local import on desktop defaults to link-in-place (copy is explicit; validate
  before registering; a moved file shows a Missing File badge and Re-locate).
  On Android never use `file_selector` for multi-GB models: it loads the whole
  file into memory. `MainActivity.kt` exposes `ir.infinit/model_import`
  (`pickGguf` via `ACTION_OPEN_DOCUMENT`, `copyUriToModelsDir` streaming in
  4 MB chunks through `ir.infinit/model_import/progress`); Dart passes a
  `content://` URI and inspects the final `.gguf` before registering.
- Every new model-hub string lives in all 6 locale files, translated in all of
  them; adding an English fallback in any shipping catalogue fails
  `test_i18n_guard.py`.
- `AssistantPage` never blocks the whole panel when no model is installed or
  loaded: the header, persisted history and composer stay usable, with a
  compact non-blocking banner (`assistant-unloaded-banner` or
  `assistant-load-card`) explaining that Core + Docs still work. Sending without
  a model returns `PARTIAL` with the exact core result, citations and
  `MODEL_UNAVAILABLE`, and history survives reopen from `assistant_state.sqlite`.
- Native LLM status `6` (`INFINIT_LLM_ERR_CTX_FULL`) maps to
  `LlmException.contextFull` / `AssistantErrorCode.contextFull` /
  `RecoveryCategory.contextFull` and surfaces as a partial answer with the
  current `n_ctx` hint; it must not be folded into `MODEL_UNAVAILABLE`. Status
  `3` (`NOT_LOADED`) stays a model-unavailable runtime error. `FfiLlmEngine`
  tracks `_WorkerState.nCtx` and clears it on free.
- Linux release bundles ship `libinfinit_llm.so` beside `libodecore.so`, with
  DT_RPATH `$ORIGIN` (assistant `CMakeLists.txt` sets `--disable-new-dtags`) and
  `libonnxruntime.so.1` next to it. `build_linux.sh` / `build_android.sh` refuse
  to fall back to online `pub get` and pass `--no-pub` to `flutter build`;
  `check_packaging.sh` verifies the assistant C ABI, `$ORIGIN` and clean-env
  `ldd` resolution for the bundle libraries and runner.

### 3.15 Geometry workbench invariants and traps

- **Parsing:** `geom::parseCoord` trims text and treats blank strings as
  missing so `req.nums[key]` and the fallback still apply. `geom::listTokens`
  splits on explicit separators (`, ; : [ ]`) while keeping internal spaces in
  `"1 + sqrt(2)"`, and whitespace-splits only matrix-like segments
  (`"1 0; 0 1"`). Keep `core/test/test_geometry.cpp` parsing regressions green.
- **Exact overflow fallback:** `geom_transform_3d` uses exact rationals first,
  but very large stretches (`diag(1e10, 2e10, 3e10)`) overflow `int64` in
  `det3Ex`. Catch `OverflowError` and return the numeric transform with a
  scale-relative SVD check (`error <= 1e-7 * max(1, max|m_ij|)`); keep the
  exact symbolic path for non-overflow inputs. A 4×4 matrix input must end in
  row `[0, 0, 0, 1]` (`geom_bad_matrix`).
- **Sign-invariant conics/quadrics:** multiplying a conic equation by `-1`
  cannot change its type or frame. Circle/ellipse require
  `-constant / lambda > 0` for both eigenvalues; hyperbola transverse axis is
  whichever `-constant / lambda > 0`. Emit hyperbola asymptotes from the
  rotated frame normals `b*u +/- a*w`, which also covers vertical lines
  (`x^2 + xy - 1 = 0`). In the quadric 4×4 determinant every column-replacement
  cofactor is `-1`, so `det4` is translation invariant.
- **Sphere/plane tangency:** clamp tiny negative `R^2 - d^2` within
  `1e-7 * max(1, R^2)` to radius 0 instead of taking `sqrt` of a negative;
  reject a genuine miss with `geom_plane_misses_sphere`.
- **Solids/coordinates:** spherical coordinates substitute `r -> rho` in the
  symbolic Jacobian. At `phi = 0/180 deg` the pole has `x = y = 0`,
  `det J = 0`; report the finite non-negative Jacobian and treat the azimuth
  round trip as vacuous there. A frustum's space diagonal is
  `sqrt((r1 + r2)^2 + h^2)` (slant height uses `r1 - r2`);
  `spherical_sector`'s conical boundary area is `pi*R*a`, and a torus requires
  `R >= r`.
- **Polygonal convexity:** same-sign turns are not enough; require the signed
  exterior turning sum to be `±2*pi` to reject pentagrams (`±4*pi`). Scale
  boundary dot products by `lengthSq` (`tol * max(1, lengthSq)`). Run
  concentric/coincident circle checks before solving the radical-centre
  equations.
- **Differential geometry:** asymptotic directions must handle the `g = 0`
  cases explicitly: `g = 0, f != 0` gives `theta = 90 deg` plus
  `atan2(-e, 2f)`; `g = f = 0, e != 0` gives only `90 deg`; all zero means
  every direction. Compute closed-loop holonomy in ambient `R^3` using the
  surface normal at `t0` so chart seams do not break it. `gauss_bonnet`
  falling back to open two-point Gauss–Legendre avoids evaluating coordinate
  poles at `u = 0, pi` in Simpson. Singular 2×2 phase systems (`det = 0`) are
  `stable/unstable_line_of_equilibria` or `degenerate_zero`, never nodes; a
  scalar multiple of the identity gets distinct orthogonal eigenvectors.
- **3D view controller ownership:** `Mesh3DViewController` attaches
  reset/zoom callbacks with an ownership token; closing fullscreen detaches
  only that owner, leaving the inline toolbar controls live. Geometry pages
  reject non-finite windows and draw plots only for `ok == true` results.
- **Boolean accumulation:** never pass one shared `ok` to consecutive
  `evalReal`/`realValue` calls (“last call wins”); use distinct flags or a
  helper that ANDs `ok = ok && local && std::isfinite(value)`.
- **calc_kernel geometry actions (GAP-01 resolved):** all 41 `geom_*`
  workbench topics are registered in `ActionRegistry` under `workbench_bridge`
  from `core/calc_kernel/src/kernel/geometry_actions.hpp` and routed by
  `WorkbenchBridgePlugin` through `ode::solveTopic`. `geom_pmf` and
  `geom_cdf` remain discrete-probability actions and are not in the geometry
  list. The bridge parses each call argument as `key=value`, stores the exact
  value text in `strs` (including explicit empty values so `listText` can
  reject empty lists), and records a finite numeric parse in `nums`; malformed
  arguments return `geom_bad_data`. Values containing top-level commas must be
  bracket-wrapped (`points=[[0,0],[1,0]]`) because `splitArgs` tracks `()` and
  `[]` but not quotes. `expandSessionEnv` adds all geometry names to
  `knownFunctions()` and masks geometry argument keys so session variables
  expand only values. Geometry steps preserve `titleKey`/`noteKey` and the
  bridge maps `!r.ok` to `r.errorCode`; geometry is never `numeric_only`.
  Keep `core/calc_kernel/README.md` and the geometry catalogue keys in sync
  across all six shipping catalogues.

### 3.16 New topic routing, optimization and complex-analysis lessons

- **Five registration points per workbench topic.** A new topic needs
  (1) its domain header + `.cpp` and CMake source-list entry, (2) dispatch in
  `core/src/workbenches/topics.cpp`, (3) registration and `knownFunctions()`
  in `core/calc_kernel/src/kernel/action_registry.hpp` and
  `human_parser.cpp`, (4) `workbench_bridge.cpp` in all four places:
  `runAdvancedAction` topic test + key list, `can_handle`, `isRawMatrixAction`,
  and the `advancedAction` boolean; (5) tests and i18n keys. Missing any point
  leaves the core green but the calc-kernel bridge returns `unknown` or drops
  numeric fields. Numeric bridge fields are parsed only from the bridge's
  fixed numeric-key list (`x0`, `y0`, `c`, `r`, `R`, `radius`, `order`); add
  any new numeric field there or it arrives only as text and `req.number()`
  silently uses its fallback.
- **Flutter workbench snapshots:** plots/charts derive from the solved result
  snapshot and frozen inputs, never live controllers (t-test uses the solved
  `df`, related rates freezes marker coordinates, envelope mode swaps and
  selector changes invalidate in-flight responses with a run token and clear
  stale results/errors). The displayed method/plan follows the reported engine
  method (e.g. indefinite integral); invalid geometric probabilities draw a
  safe chart; one-sided integral bounds round-trip through canonical form.
- **Workbench checks are the verdict.** `addCheck(...)` with `ok=false`
  clears `verified`; wrap handlers with `checked()`/`syncVerified` so the
  invariant holds even after a later failure. Tests and the external adapter
  (`topic_valid`) require `ok && verified` and every check `ok`; never force
  `true` in an adapter when a live verified route exists. Keep `closedForm`
  and `numericOnly` honest: Newton/contour/spectral numerics are
  `numericOnly=true, closedForm=false`; exact KKT/SOS/residue results are
  closed form.
- **Hermitian eigenvector layout.** `linalg_adv::hermitianEigen` returns
  ascending eigenvalues and eigenvectors as the *columns* of `vectors`
  (`AV = V D`). Index `vectors[i][col]`, never `vectors[col]` as a row; reading
  row `col` silently gives the wrong Rayleigh endpoint (the
  `check.opt_rayleigh_extremal_eigenvectors` check caught this in
  `optimization.cpp`; regression in `test_linear.cpp`).
- **Complex analysis workbench** (`core/src/analysis/calculus/complex_analysis.cpp`,
  routed as `complex_analysis` with five `case` values): `splitRealImag` needs
  the substituted expression after `simplifyStrong(expand(substitute(f, "z",
  x + i*y)))`; harmonic conjugates integrate `u_x` in `y` and fix the remainder
  with `g'(x) = -u_y - v0_x`; contour integrals use the periodic trapezoidal
  rule (compare `N=64` vs `N=128` and the Cauchy formula); residues use
  `cancelCommon(together((z-z0)^m f))` differentiated `m-1` times, divided by
  `(m-1)!`, cross-checked by a small-circle contour. Complex transcendental
  checks evaluate `exp(ln z)`, `sin^2+cos^2`, Euler and `cosh^2-sinh^2` through
  `evalComplex` and report `numericOnly=true`.
- **i18n keys in new workbenches:** every literal `check.*`/`step.title.*`/
  `step.note.*` key emitted by C++ must be inserted in sorted order in all six
  shipping catalogues with real translations. The guard's L2 scan also derives
  `step.note.<name>` from `step.title.<name>` and scans `failCode` codes; a
  new key left in English fails `test_i18n_guard.py` and `report.py --check`.

---

## 4. Request flow

```
Flutter page
  -> NativeEngine (dart:ffi)
  -> ode_solve(JSON)
       -> JSON parse
       -> handleRaw(): dispatch by mode
       -> solveODE / calculus / topic / graph
            parse -> classify -> solve -> build steps/checks
       -> resultJson(): plain + pretty + LaTeX
  -> SolveResult.fromJson
  -> ResultView
```

Library lookup order lives in `app/lib/src/engine/native_engine.dart` and starts with
`INFINIT_LIB`. Do not hard-code a new path without updating that order.

---

## 5. Build, test and release

### 5.1 Build the core

```bash
./scripts/common/build_core.sh          # Ninja, Release, tests ON
```

`ctest` does **not** rebuild. After editing C++, run `scripts/common/build_core.sh` first.
A new workbench must also be declared in `core/src/workbenches/internal.hpp`,
added to `core/CMakeLists.txt` and routed in `core/src/workbenches/topics.cpp`;
targeted `ctest -R` can pass while the full `run_tests.sh` still fails an i18n,
route or contract guard.
To rebuild only one native test target:

```bash
cmake --build core/build --target odetest_regression -j4
```

### 5.2 Test gates

```bash
# all gates, the recommended command
./scripts/common/run_tests.sh

# individually
ctest --test-dir core/build --output-on-failure
ctest --test-dir scanner/build --output-on-failure
cd python && python3 -m pytest -q
cd python && python3 tests/compare_cpp.py
cd app && flutter analyze && flutter test
```

Notes:

- Run pytest from inside `python/`. From the repo root the import fails with
  `ModuleNotFoundError: infinit_engine`.
- `compare_cpp.py` can be run from `python/` (`python3 tests/compare_cpp.py`).
- Flutter is pinned to **3.47.8** in CI. A newer local SDK may add
  `info`-level deprecations (e.g. `material.dart`); errors/warnings are what
  matter.
- Scripts `build_linux.sh` and `build_android.sh` accept `FLUTTER_BIN` pointing
  to a Flutter SDK `bin` directory when the default SDK is not the desired one.
- Flutter tests and the native audits need the recognizer library on the
  loader path:
  `LD_LIBRARY_PATH="$PWD/../scanner/third_party/onnxruntime/lib" flutter test`
  inside `app/`, and
  `LD_LIBRARY_PATH="$PWD/scanner/third_party/onnxruntime/lib"` for
  `check_docs.sh` / `check_contract.sh` from the root.
- Local APK builds need
  `--android-skip-build-dependency-validation`:
  `bash scripts/android/build_android.sh --android-skip-build-dependency-validation`.
  If the Gradle cache has no `io.flutter:x86_64_release` jar for the active
  Flutter revision (and the network refuses it), build arm64 only:
  `INFINIT_ANDROID_ABIS=arm64-v8a flutter build apk --release --no-pub --split-per-abi --target-platform android-arm64 --dart-define=INFINIT_NEURAL_SCANNER=true --android-skip-build-dependency-validation`
  from `app/`; the output is `app-arm64-v8a-release.apk`.
- `flutter test`/`pub get` may rewrite `app/pubspec.lock` when the local SDK
  differs. Do not commit that churn unless you intentionally upgrade Flutter.
- Scanner changes have an extra gate: rebuild `core/build` (readings load
  `core/build/lib/libodecore.so`) and `scanner/build`, then run
  `scanner/tools/run_corpus.py` (section 3.9) and record exact match and timing.
- The audit guards are cheap enough to run with every change:
  `bash scripts/audit/check_i18n.sh`, `check_versions.sh`, `check_license.sh`.
  `run_tests.sh` calls all of them.
- The agent harnesses run with `make harness` (`scripts/run_all_harnesses.py`):
  `harness_i18n_guard.py` wraps the real L0/L1c guard and reports stale
  allowlist entries and English sentences left in shipping catalogues; `harness_mathrecog_eval.py` gates the
  pinned recognizer readings in `testdata/mathrecog_eval.jsonl` (pytest runs
  the same scorer via `python/tests/test_mathrecog_golden.py`; regenerate the
  manifest with `scanner/tools/run_corpus.py --json-out` on an ONNX build after
  a model/preprocessing change, never lower the thresholds silently); the
  third suite runs the Flutter UX goldens, narrow-layout and accessibility
  tests. All write JSON under the git-ignored `reports/` and use exit 0 pass
  / 1 regression / 2 environment error.
- Flutter golden tests are part of the contract. After an intentional visual
  change, regenerate the affected images with
  `flutter test --update-goldens <test>` and inspect them; never lower the
  comparator tolerance to make a stale golden pass. The harness must pin
  `EditableText.debugDeterministicCursor = true` before pumping, or the cursor
  blink makes goldens flaky.
- Do not keep typed gate counts here: run the commands above for the current
  numbers and say which build they came from (for example with or without the
  recognizer, and with `-DINFINIT_PORTABLE_OVERFLOW` when relevant).
- Python oracle/regression tests need `statsmodels>=0.14` (pinned in
  `python/requirements.txt`); CI installs it. If a regression test imports
  statsmodels locally, install the requirements first.
- `scripts/common/build_core.sh` defaults `INFINIT_RECOGNIZER=1`, matching the
  Linux release; `INFINIT_RECOGNIZER=0` is only for a deliberate scanner-free
  build. The recognizer tests still need the staged ONNX Runtime under
  `scanner/third_party/onnxruntime` and the model files under
  `scanner/data/model_v2`; without them the engine reports the recognizer off.
  Parallel Flutter test files must pass a private `stageRoot` to
  `ScannerEngine.load` (and `ScannerModelAssets.stage` uses a unique staging
  directory) instead of racing on the per-user model directory.
- `scripts/common/build_core.sh` forwards `INFINIT_BENCHMARK_DIR` when it is
  set, so the `ODE_BUILD_BENCHMARKS=ON` build used by `run_tests.sh` can point
  at a pinned local checkout instead of the default `~/benchmark`.
- The Weekly sanitizer job must build `core/build` before the Python bug-hunt
  suites: `python/bughunt/harness.py` defaults to
  `core/build/lib/libodecore.so`, so an earlier run fails or tests stale code.
  It also installs `fonts-noto-core` alongside `clang` because the mixed
  harness runs Flutter goldens that need Noto Sans Mono.
- `scripts/audit/verification_inventory.py` parses test sources from
  `core/calc_kernel/CMakeLists.txt`; those paths are relative to `calc_kernel/`
  and must keep that prefix, or `_ctest_collection()` looks for nonexistent
  `core/test/*` files and misroutes the kernel suite. The kernel C ABI header
  root is `core/calc_kernel/include/calc_kernel/c_api.h`.
- In `metamorphic.py`, `probability_moments` cross-checks the `DescrStatsW`
  weighted result against both scipy and the engine's own output. Keep that
  two-way comparison when extending a reference-library check.
- `test_i18n_guard.py` scans the filesystem, not Git: even git-ignored
  `reports/` files with Persian UI copy fail L0. Keep non-English XML/log
  evidence outside the repository (for example `/tmp/opencode/`).
- Tests that were skipped on a missing artifact can hide stale tests for a
  deleted pipeline: `test_dataset_metrics.py` and its `make_dataset.py` /
  `metrics.py` tools outlived the classical scanner and its glyph bank, so they
  were removed with that cleanup rather than left as permanent skips.
- For parser, JSON API or numeric changes, run `bash scripts/audit/fuzz_api.sh`
  and, when the toolchain has them, an ASan/UBSan build. A crash, hang or
  sanitizer report is a bug.

### 5.3 Release

- CI: `.github/workflows/ci.yml` (native, python, flutter),
  `.github/workflows/clang-tidy.yml` (manual clang-tidy; diff by default, full
  with subproject selection via `workflow_dispatch` inputs),
  `.github/workflows/codeql.yml` (C/C++, Python, Actions security-extended
  scan), `.github/workflows/sanitizers.yml` (weekly plus manual `suite`
  selector for ASan/UBSan/LSan, TSan, scanner and assistant sanitizer runs),
  and `.github/workflows/weekly.yml` (Python bug-hunt/harnesses and
  benchmarks). CI, clang-tidy and CodeQL are
  manual-only (`workflow_dispatch`); run them from the Actions tab when needed.
  Every workflow must declare minimal `permissions:` explicitly (`ci.yml` uses
  `contents: read`). CodeQL `paths-ignore` does not suppress compiled C/C++
  `third_party/` results, so `codeql.yml` analyzes `c-cpp` with `upload: never`,
  strips results under `third_party/` and `scanner/third_party/` from the SARIF
  with Python, then uploads it via the same SHA-pinned `upload-sarif` action.
  Prefer `static_cast<std::size_t>`/`long long` on multiplication operands that
  index vectors so CodeQL's integer-multiplication-cast rule stays clean.
  Weekly keeps its Sunday schedule plus `workflow_dispatch`. The Flutter job
  downloads the native `core-build` artifact and does not install
  `libopencv-dev`: the scanner has no OpenCV dependency, and Dart camera tests
  drive a fake Android `MethodChannel`.
- Release: `.github/workflows/release.yml`. `workflow_dispatch` bumps the
  version in `app/pubspec.yaml`, commits, tags and builds. Tags use the `v`
  prefix and omit a zero patch (`vX.Y` for app version `X.Y.0`; non-zero
  patches keep all three parts). Pushing a `v*` tag builds the version already
  in `pubspec.yaml`; the tag must match it.
- Asset set is fixed at **10 files**: Linux 4 (`.tar.gz`, `.deb`, RPM,
  AppImage), Android 3 (universal, `arm64-v8a`, `x86_64` — 32-bit Android was
  dropped), Windows 2 (`Setup.exe`, portable zip), plus `SHA256SUMS`. Latest
  release tag is `v1.2` (1.2.0); `v1.1.5` is a tag without a published GitHub
  Release.
- Moving an existing tag (for example after a packaging fix) triggers a full
  rebuild: the tag push runs `release.yml`, which replaces every asset from the
  new commit in about 10–11 minutes; `gh run watch <id> --exit-status` is the
  simplest check. `cancel-in-progress` is `false`, so never move a tag twice
  while a run is still going; the second run queues and races the first for
  the same assets.
- GitHub HTTPS can drop with `TLS connect error: ... unexpected eof while
  reading` (or a `000` from `curl`) while DNS still resolves. It is transient:
  retry the push instead of rewriting history or changing the remote. A commit
  can sit locally, verified, until connectivity returns.
- A tag build checks `scripts/common/bump_version.py --show` against the tag. A
  mismatch fails in "Version and tag" before any build starts.
- Verify a finished release through the GitHub API without `gh`:
  `/repos/<owner>/<repo>/releases/tags/<tag>` lists asset sizes and upload
  times, and `/actions/runs?per_page=5` shows the workflow conclusion.
- To inspect a large Windows zip without downloading it, request the last few
  MB with an HTTP Range request, build a sparse file of the full size and read
  its central directory with Python `zipfile`. This is how the debug/Java DLL
  bloat was found; see section 3.9.

### 5.4 Linux bundle: FlexiBLAS and runtime libraries

`scripts/linux/build_linux.sh` is the only supported Linux bundle builder. It has
traps that already caused a release abort:

- **FlexiBLAS abort.** `libodecore` links the FlexiBLAS wrapper, which loads
  its backends from `<dir of libflexiblas>/flexiblas`. A bundle that ships the
  wrapper alone aborts on the first BLAS call:
  `flexiblas  Failed to load the BLAS fallback library.  Abort!`.
  The script copies `libflexiblas_fallback_lapack.so` and
  `libflexiblas_netlib.so` into `bundle/lib/flexiblas/` and fails clearly if no
  backend is found. Resolve the backend directory from the freshly built
  `libodecore`, not from the bundle.
- **No system libraries.** The bundle must not carry GTK, glib, gdk-pixbuf,
  jpeg/png, pcre, fontconfig, freetype, harfbuzz or cairo; those pull
  distro-only SONAMEs. Follow only `ldd libodecore` for the engine's own
  dependencies.
- **`grep -q` under `pipefail`.** A verification pipeline such as
  `ldd ... | grep -q 'not found'` makes `grep` exit at the first match, the
  producer dies of SIGPIPE, and `set -o pipefail` reports the whole check as
  failed. Use `grep ... > /dev/null` in these checks.
- **RPM `check-rpaths`.** Fedora rejects build-path RUNPATHs; the bundled
  Flutter plugin `libfile_selector_linux_plugin.so` currently trips it. This is
  a packaging issue, not an engine issue; fix the RUNPATH with
  `patchelf`/CMake, do not delete the check.
- **Offline builds.** `build_linux.sh` and `build_android.sh` run
  `flutter pub get --offline`, fail instead of retrying online, and pass
  `--no-pub` to `flutter build`. The release bundle also carries
  `libinfinit_llm.so` with `$ORIGIN` rpath and `libonnxruntime.so.1` beside
  `libodecore.so`; verify with `check_packaging.sh`, whose clean-env `ldd`
  unsets `INFINIT_LLM_LIB` and `LD_LIBRARY_PATH`.
- `dist/` artifacts are not evidence that the current tree works. If they
  predate a bundle fix, say so and rebuild locally if needed.


### 5.5 README images

The two README composites live under `docs/images/`. No capture or framing
pipeline is kept in the repository.

## 6. Where to change what

| Task | Files | Also update |
|---|---|---|
| New first-order ODE family | `core/src/differential_equations/ode/first_order.cpp` (`firstOrderForms`, dispatch), declared in same-directory `internal.hpp` | `docs/engine/classification_order.md`, native + Python regressions |
| Parser / implicit multiplication | `core/src/foundation/expression/parse.cpp` | regression tests, `docs/engine/expressions.md` if syntax |
| Simplification | `core/src/foundation/expression/expr.cpp`, `algebra.cpp`, `simplify_strong.cpp` | `test_simplify.cpp`, verify idempotence |
| Integral / derivative | `core/src/analysis/calculus/*.cpp` + `internal.hpp`, `calculus_more.cpp` | `test_calculus*.cpp`, `python/tests` |
| New topic | the owning `.cpp` in its math domain (`algebra/linear_algebra/`, `differential_equations/workbenches/`, `probability/workbenches/`, `statistics/workbenches/`, `discrete_mathematics/workbenches/`, `analysis/transforms/`, `analysis/calculus/`); dispatch stays in `core/src/workbenches/topics.cpp` or `workbenches/discrete_probability/topics_discrete.cpp` | `core/CMakeLists.txt`, `calc_kernel/src/kernel/action_registry.hpp`, `human_parser.cpp`, `workbench_bridge.cpp` (four places), 6 locale files, `test_curriculum_topics.py`, `test_topic_edges.py`, app catalog |
| New calculus mode | `core/src/analysis/calculus/calculus_more.cpp` / `calculus_apps.cpp`, dispatch in `core/src/api/request_handling.cpp` | API docs, Python audit, Flutter page |
| Graph mode | the owning `core/src/visualization/plotting/*.cpp`, request in `core/src/api/graph_json.cpp` | shape assertions in tests |
| Flutter page | `app/lib/src/domains/<domain>/pages/` (generic workbenches: `app/lib/src/shared/workbenches/`), `_page` switch in `app/lib/app/shell/page_factory.dart` | page index, nav entry, command palette, widgets tests |
| Nav entry / icon | `_navSections` in `app/lib/app/shell/navigation/navigation.dart` | reserved index list, `kTopicCatalog`, 6 locales |
| Home header / wordmark | `_Header` in `app/lib/app/shell/header.dart`, `_screenTitle` in `app/lib/app/shell/home_screen.dart` | `InfinitMark` sizing, RTL check, home goldens. The header is transparent over the page background; do not paint a card surface behind the bar. The desktop sidebar toggle uses the Material panel icon (`Icons.view_sidebar_outlined`) rather than an OS hamburger/menu glyph. |
| Adaptive shell / layout width | `app/lib/src/shared/ui/breakpoints.dart`, `app/lib/app/shell/home_screen.dart`, `navigation/navigation.dart`, `header.dart`, `app/lib/src/shared/ux/two_pane.dart` | Keep the four tiers and keys (`nav-bottom`, `nav-rail`, `nav-side`, `tools-page`, `tools-search`, `two-pane-divider`); update shell tests and matrix goldens together. See section 2.3. |
| Native window chrome | `app/linux/runner/my_application.cc` (GTK header bar CSS, system window buttons), `app/windows/runner/flutter_window.cpp` (DWM caption colours), `DesktopChromeSync` in `app/lib/src/shared/ui/desktop_chrome.dart` | `infinit/system_ui` method `chrome` sends the resolved app palette (`dark`, `background`, `foreground`, `muted`; computed from settings, not `Theme.of`, so theme animation sends no intermediate colours). `background` is the `backgroundAlt` gutter/sidebar tone so the native title bar joins the desktop sidebar instead of forming a lighter band above it, and `line` paints the faint hairline under the GTK header bar (matching the app header/card borders). Linux startup defaults match the dark charcoal gutter (`#141414` header, `#2B2B2B` line, `#ECECEC` ink, `#9A9A9A` muted) so launch never flashes pure black. Linux repaints `headerbar.infinit-header` and draws the three window buttons as tinted alpha masks of the desktop's own glyphs: on KDE (window decorations are not in the icon theme) first `~/.config/gtk-3.0/assets/{minimize,maximize,maximized,close}-normal.svg` generated by kde-gtk-config, then `breeze-<stem>-symbolic.svg` from the Breeze/Breeze-Dark theme assets; elsewhere the GTK icon theme's `window-minimize/maximize/restore/close-symbolic` names; Cairo primitives only if nothing resolves. Windows keeps native system caption buttons and sets `DWMWA_CAPTION_COLOR`/`DWMWA_TEXT_COLOR`/`DWMWA_BORDER_COLOR` (Win11) plus immersive dark mode. Flutter goldens never show this native chrome; the Linux runner change needs a desktop rebuild and the Windows runner is only verified when compiled on Windows. |
| Theme palettes | `app/lib/src/shared/ui/theme.dart` (`OdePalette`, `OdePaletteSurfaces`, `OdeColors.themed`, `buildOdeTheme`), `app/lib/app/shell/app_state.dart` (`setPalette`, `load`), `app/lib/src/features/settings/pages/settings_page.dart` (palette swatches) | Eight named palettes: six dark (`indigo`, `catppuccin`, `dracula`, `nord`, `gruvbox`, `tokyo_night`) and two light (`paper`, `frost`). `indigo` keeps the exact Cursor Charcoal surfaces (`#181818` canvas, `#141414` gutter, `#1F1F1F` card, `#252526` elevated, `#2B2B2B` border, `#ECECEC` ink, `#9A9A9A` muted); every palette carries its own `OdePaletteSurfaces`, accents for both modes and a native `brightness`. The palette is the sole appearance control: `AppSettings.isDark` derives from `OdePalette.byId(_palette).isDark`, `infinit_app.dart` builds one `MaterialApp` theme from that brightness, and there is no `themeMode`, `setThemeMode`, drawer switcher or separate stored `theme`. Legacy `theme` keys are ignored and no longer rewritten; legacy palette ids migrate `ocean -> frost`, `amber -> paper`, `graphite -> indigo`, `rose -> dracula`, `emerald -> gruvbox`. `OdeColors.themed` uses the native surfaces when `dark == palette.isDark`, keeps the opposite-mode fallback for component tests, and lets high-contrast overrides win. Settings shows the eight palettes in a responsive grid of `_PaletteSwatch` tiles keyed `palette-option-<id>` with name and Light/Dark indicator: one row of eight on full-width desktop, two complete rows of four on narrower desktops/tablets, two columns on phones. Study WebView CSS tokens and `darkMode` follow the active palette. Every custom `_SwitchRow` switch carries `Semantics(label: title)` so the settings tap-target test passes once the shorter page brings it into the phone viewport. `pageBackground(c)` always paints a solid `c.background` fill in every palette (dark included); the desktop sidebar and rails own the darker `backgroundAlt` panel tone, so the transparent app header sits on the uniform page background. Normal palettes lift the native `line` toward ink (22% dark / 18% light; `outlineVariant` equals `line`) so borders, dividers and hairlines stay readable; high contrast uses `#6A6A6A` dark / `#7C8BA1` light. Test harnesses pick `indigo` for dark goldens and `frost` for light ones; do not reintroduce a light/dark/system selector. Assert palettes and migration in `test/theme_switch_test.dart` and `test/nonmath_settings_test.dart`, WCAG contrast for every palette/mode in `test/contrast_test.dart`, and regenerate the matrix goldens after visual changes. Retired mode locale keys were removed from all six catalogues. |
| Android launcher icon | `app/android/app/src/main/AndroidManifest.xml`, `MainActivity.kt`, `app/tool/generate_brand_icons.py`, `app/tool/build_brand.py` | The launcher icon is fixed: `MainActivity` is the only MAIN/LAUNCHER entry and owns `@mipmap/ic_launcher` / `@mipmap/ic_launcher_round`; changing the in-app palette never recolors or switches it. `generate_brand_icons.py` is the only writer of `res/drawable-*/ic_launcher_foreground.png` (flat `#4F8DF7`) and `ic_launcher_monochrome.png` (pure white), plus the legacy mipmaps, splash and desktop icons; `build_brand.py` must not write Android launcher resources. A past regression let `build_brand.py` overwrite the xxxhdpi foreground and monochrome with ink `#0F1B33`, so the adaptive icon faded into its black background on API 26+; `test/brand_icons_test.dart` now guards the accent and monochrome colours at all five densities. Do not reintroduce per-palette `activity-alias` entries, a launcher trampoline activity, generated per-palette icons or a `set_launcher_icon` method-channel call. Confirm `adb shell cmd package query-activities --brief -a android.intent.action.MAIN -c android.intent.category.LAUNCHER` lists exactly one `ir.infinit` entry. |
| Quick Solve Home / input | `SolveHomePage` in `app/lib/app/shell/home.dart`; `_solveHome`/`_homeNotebook` in `app/lib/app/shell/page_factory.dart`; `MathEditorView`/`MathEditorController` in `app/lib/src/shared/editor/`, `MathKeyboard` in `app/lib/src/shared/ux/math_keyboard.dart`, `AppSettings.inputMode` in `app/lib/app/shell/app_state.dart` | Keep `solve-home`/`notebook`/`home-scroll` contracts, persisted `solve-mode-2d`/`solve-mode-text` + `input-mode-2d`/`input-mode-text`, focus-gated compact keyboard with `keyboard_hide`/`math-keyboard-dismiss`, inline `home-result`/`home-open-notebook`/`home-explain-assistant`, continuity strip and seven `home-area-$i` cards; update `solve_home_test.dart`, widget/narrow/a11y tests and home goldens together. See section 2.4. |
| Dedicated notebook | `NotebookPage` in `app/lib/src/features/notebook/pages/notebook_page.dart`, `notebook_cell_card.dart`, `notebook_result_view.dart` | Sticky tonal toolbar with grouped `+ Math`/`+ Note` (`notebook-add-math`/`notebook-add-note`), Run all, `notebook-variables` (desktop labelled pill; narrow plain icon button with badge), direct `notebook-open` when a store exists, File and `notebook-overflow` menus (Scan, Handwrite, Markdown, Restart, Undo, Clear outputs, History); cell output/result quick actions; `OdeBreakpoints.inspectorWidth`; tests interact through the overflow menu, not removed inline buttons. See section 2.4. |
| Workbench forms & charts | `app/lib/src/shared/widgets/calc_widgets.dart` (`ResponsiveFormGrid`), `app/lib/src/shared/widgets/result_answer_card.dart`, `result_tabs.dart`, `steps.dart`, `app/lib/src/shared/charts/plot_shell.dart`, `plot_canvas.dart`, `plot_widgets.dart`, `plot_3d.dart`, `app/lib/src/domains/geometry/widgets/{solid_preview,implicit_surface_plot,param_surface_plot,view3d}.dart` | Shared responsive forms, painted two-pane placeholder, interactive `MathPlot`, unified `PlotCard`/`PlotToolbar`/fullscreen, shared `PlotCanvasController`/`Mesh3DViewController`; update `workbench_charts_test.dart` and `ui_qa_matrix_test.dart`; keep chart test contracts (single `CustomPaint` in `GraphTopologyView`, `Mesh3DView` reset badge, legend/caption placement, canvas-anchored `MathPlot`). See sections 2.6 and 10c of `docs/ui/design_system.md`. |
| Examples | `ExampleList` in `app/lib/src/shared/widgets/learning.dart`, `ExampleRow` in `app/lib/src/shared/widgets/calc_widgets.dart` | module rows always visible; each module list collapses under `examples-toggle`, rows out of the tree when closed, 20 module pages |
| Result view | `ResultView` and `ResultAnswerCard` in `app/lib/src/shared/widgets/`; `ResultPlotPaneScope` in `result_scopes.dart`; `TwoPaneWorkbench` in `app/lib/src/shared/ux/two_pane.dart` | Steps is the default segment; Plot/Verification/Families are conditional; overflow `result-more-actions` holds copy/LaTeX/bookmark/edit; tinted `result-answer-header` band and quick actions `result-copy-answer`/`result-bookmark`; pilled scrolling tabs and numbered step rail. At `>=900` body width with `plot`, the right pane docks the plot and `ResultPlotPaneScope(docked: true)` hides the Plot tab. See sections 2.5, 2.6. |
| Assistant surface | `AssistantPage`, `GlobalAssistantHost`, `AssistantModelSettingsSheet` in `app/lib/src/features/assistant/` | Pinned composer above `viewInsets`; docked side panel at `>=1280` (`global-assistant-panel`, `assistant-panel-expand`), modal overlay side sheet at 1024–1279 (`global-assistant-barrier`), FAB below 1024; header status pill, New Chat and starter chips; composer inline `assistant-model-picker` chooses/loads/unloads installed models and opens Manage models (never auto-loads); runtime controls (threads/context/HF) stay in `assistant-model-settings-sheet`. Do not add inline LLM controls back to Settings. See section 2.5. |
| Settings page | `app/lib/src/features/settings/pages/settings_page.dart`, `AppSettings` in `app/lib/app/shell/app_state.dart` | Four sections (Appearance & Language, Math Preferences, Assistant, Data & About); palette swatches `palette-option-<id>`, angle unit `angle-unit-deg`/`angle-unit-rad`, assistant enable/floating switches and model-settings/manage-models buttons, preferences export/import. Retired toggles remain stored but are not rendered; update `settings_groups_test.dart` and matrix goldens together. See section 2.5. |
| Math surface styling | `MathBlock` in `app/lib/src/shared/widgets/math_text.dart`, `MathInputField` in `app/lib/src/shared/ux/math_input.dart` | flat surface, accent rule, workbench goldens |
| Flutter goldens | `app/test/goldens/matrix/`, `design_golden_test.dart` | regenerate and inspect; never lower tolerance |
| Hosted study site | `amirx011/infinit-study` repo (GitHub Pages), `app/lib/src/features/study/study_site.dart`, `app/lib/src/features/study/pages/study_browser_page.dart` | hosted URL/navigation allow-list; only HTTP/resource failures on the hosted document path are fatal (ignore favicon/subresource errors; Android omits `isForMainFrame`), error state offers retry + external browser; assistant library cache stores only non-empty indexes; fixture payload tests; `infinit-study` guards its own 65-article/4 MiB artifact |
| Linux bundle runtime | `scripts/linux/build_linux.sh` | FlexiBLAS backends, forbidden system libs, `ldd` checks |
| Scanner input / preprocessing | `scanner/src/image.cpp` | corpus run (section 3.9), 384×384 and EXIF cases |
| Scanner model / decoding | `scanner/src/onnx_engine.cpp`, `tokenizer.cpp` | greedy/beam parity, `scanner_tokenizer` test |
| Ink path | `scanner/src/ink.cpp`, `scanner_api.cpp` | `scanner_ink`, board goldens |
| LaTeX conversion | `core/src/foundation/presentation/latex_doc.cpp` | `test_latex_doc`, `test_pipeline`, round trip 324/324 |
| Camera (Android) | `MainActivity.kt`, `camera_page.dart` | channel tests, Android-only, no system-camera intent |
| Confirmation card | `app/lib/src/features/scanner/flow/scan_confirm.dart` | `scan_confirm_test.dart`, 6 locales |
| Release packaging | `.github/workflows/release.yml`, `scripts/linux/package_*` | asset-count test, docs |
| Agent harnesses | `scripts/harness_*.py`, `scripts/run_all_harnesses.py`, `testdata/mathrecog_eval.jsonl` | `scripts/README.md`, `SKILL.md section 5.2`, `make harness` |
| Windows DLLs | `scripts/windows/build_windows.ps1` | bundle ships only the engine, ONNX Runtime (when enabled) and optional assistant runtime; no OpenCV DLLs |
| Skill references | `references/`, `docs/skills/` | update `SKILL.md`; links relative to each reference folder; no project code |

---


## 7. Casebook

Durable lessons from past bugs live in sections 3 and 8; the assistant casebook is
`references/assistant-lessons.md`.

## 8. Do not touch (hard rules)

1. **Do not reorder first-order or higher-order classification.** First match
   owns the label; `alsoForms` reports the overlap. Changing order changes
   labels, steps and user-visible explanations.
2. **Do not weaken or bypass verification** (`verifyExplicit`,
   `explicitInitialConditionsHold`, the exact-potential derivative check, the
   numeric certificate) to make a test pass.
3. **Do not fabricate a particular solution, closed form or exact sum.** Use the
   named error or an `Integral` node.
4. **Do not put floating point into the symbolic answer path.**
5. **Do not ship SymPy/Python.** The APK must stay native-only.
6. **Do not rename or remove JSON fields** consumed by the app. Add new fields
   instead.
7. **Do not use unguarded `__int128` or unguarded integer arithmetic.** Any
   `__int128` path must be behind `__SIZEOF_INT128__` with a portable fallback
   (section 3.2); MSVC has no `__int128` or GCC overflow builtins.
8. **Do not change the `Deriv` jet semantics** (`dependsOn` false) or the
   canonical `Add`/`Mul` ordering without a full audit of substitution,
   differentiation, printing and the numeric compiler.
9. **Do not add Persian/Arabic text in `app/lib/**/*.dart`.** User-facing
   strings go through `app/assets/i18n/`; non-UI Persian/English input
   vocabulary for the assistant lives in
   `app/assets/assistant/study_i18n_terms.json` and is loaded at runtime. The
   i18n leak guard enforces this; regex literals may use `\uXXXX` escapes and
   the allowlist only shrinks.
10. **Do not add a page index or nav entry without wiring** `_page`, the
    reserved list, `kTopicCatalog`, the locale keys and the widget tests.
11. **Do not commit `/tmp` audit scripts as product code.** They are campaign
    tools; durable cases belong in `python/tests` and `core/test`.
12. **Do not add a second recognizer, glyph template bank or classical
    fallback.** One ONNX reader; the weights are staged and SHA-256-checked, not
    committed.
13. **Do not insert a camera reading without the confirmation card.** Shutter ->
    detect -> `Insert`/`Review`/`Retake`; the field is never written before
    `Insert`.
14. **Do not bring back the system camera or a desktop in-app camera.** No
    `ACTION_IMAGE_CAPTURE`, no FileProvider, no leaving the app for a photo;
    the in-app Camera2 camera is Android-only.
15. **Do not chase one corpus image with a special-case rule.** Change the
    reader or converter, re-run the whole corpus and record before/after.
16. **Do not lower a golden tolerance, skip a golden test or hand-edit a golden
    image** to make a visual change pass. Regenerate, inspect, commit.
17. **Do not commit `app/pubspec.lock` churn** from a newer local Flutter SDK
    unless the upgrade is intentional.
18. **Do not report a green result you did not measure.** A stale count, an
    unrun test or a "should work" is a fail.
19. **Do not quote scanner accuracy beyond the measured corpus.** 48/48 on the
    C++ path and 36/36 through Dart are corpus numbers, not a promise for
    arbitrary handwriting; update `docs/skills/references/scanner-contract.md`
    and `scanner/README.md` when you re-measure.
20. **Do not copy a reference without fixing its internal links.** Paths are
    relative to the reference's own folder; a link that works in the source can
    be dead in the copy. The same applies to `symbols.md` and
    `flutter-integration.md`.

---

## 9. Known honest limitations (as of this campaign)

| Case | Result | Why |
|---|---|---|
| $y' = 1 + y^2 - \frac{1}{x^2}$ | `ode.f19` | Riccati with no elementary particular solution; reduces to $u'' + (1 - 1/x^2)u = 0$, Bessel order $\sqrt{5}/2$; SymPy also fails |
| $L\{\sin(2t)/t\}$ | named refusal | non-elementary transform |
| $y' = \frac{1}{x^2+y^2}$ | named refusal | no supported family |
| $(2xy+3)y' = y^2+2x$ | named refusal | no supported family |
| $x\,dy/dx - y^2 = x$ | named refusal | no elementary closed form |
| `2*x*y'' + y' - y = 0` | unsolved | scaled-oscillator rule is for positive $q$ only |
| `sturm_liouville_singular` | ellipsis in solution | intentional display of an infinite eigenvalue list |

Scanner (honest, not engine):

| Case | Result | Why |
|---|---|---|
| Android camera unavailable or permission denied | "camera unavailable" with retry | Camera2 start failed; gallery, handwriting and typing still work |
| Desktop in-app camera | not offered | desktop scans come from a photo, the handwriting board or typing |

Assistant runtime (honest, not engine):

| Case | Result | Why |
|---|---|---|
| Any assistant generation | CPU only | `INFINIT_LLM_VULKAN` is `OFF` in `assistant/CMakeLists.txt` and every request sends `n_gpu_layers = 0`; no GPU/Vulkan path is implemented, so latency is CPU-bound and RAM only holds weights and KV cache |

An honest refusal is **not** counted as a wrong answer.

---

## 10. Campaign state, releases and measured baseline

No state file: releases and history are in `git log` and the tags, and measured
gates are whatever `./scripts/common/run_tests.sh` prints now. Never carry typed
gate numbers here; they go stale in a week.

---

## 11. Definition of done

Before claiming a change is complete:

1. `./scripts/common/build_core.sh` succeeds.
2. `ctest --test-dir core/build --output-on-failure` is fully green (also test
   `-DINFINIT_PORTABLE_OVERFLOW` for portable-arithmetic changes).
3. `cd python && python3 -m pytest -q` is green (and you added a regression
   for every fixed bug).
4. `python3 tests/compare_cpp.py` has no failures.
5. `cd app && flutter analyze` has no errors/warnings and `flutter test` is
   green (if UI changed).
6. New user-visible text exists in all 6 locale files with identical keys and
   placeholders.
7. If classification, API or architecture changed, the matching document is
   updated in the same commit.
8. If the scanner changed, `ctest --test-dir scanner/build` is green **and** the
   benchmark in section 3.9 has been re-run with before/after numbers.
9. If the camera or confirmation card changed, the camera/confirm widget tests
   are green and nothing inserts a reading without `Insert`.
10. The commit message states the root cause, not just the symptom.
11. If the change is visual, the affected goldens are regenerated and
    inspected, and no tolerance was lowered.
12. All audit guards in `scripts/audit/` (the set run by
    `scripts/common/run_tests.sh`) pass.
13. Every durable lesson from the task is saved in this skill (`SKILL.md`)
    and stale or duplicate facts were pruned.
14. License compliance is verified: `bash scripts/audit/check_license.sh` and
    `bash scripts/audit/check_model_catalog.sh` pass, an SPDX SBOM generated by
    `scripts/audit/generate_sbom.sh` passes
    `python3 scripts/audit/check_license_policy.py --sbom <file>`, and
    `bash scripts/audit/check_packaging.sh` confirms packaged legal texts,
    Android legal assets, and no GPL shared libraries in the Linux bundle.
15. The affected user journey has been run on Android and on Linux desktop
    before reporting completion.

---

## 12. Quick recipes

### Add a Python regression for an ODE

Append to `IVP_CASES` / `SYMBOLIC_CASES` in
`python/tests/test_agentic_suite.py`, or write a focused test asserting
`result["ok"]`, `result["verified"]` and the solution (or the honest error
code). The engine is loaded through ctypes from
`core/build/lib/libodecore.so`.

### Add a native regression

Add a block in `core/test/test_regression.cpp` using `solve(...)` and `expect`.
Rebuild with `cmake --build core/build --target odetest_regression -j4`.

### Add a locale key

Add the same key and placeholders to all six shipping files in
`app/assets/i18n/` (all are `shipping` in `locales.json`), run
`python3 scripts/i18n/gen_keys.py`, use `I18nKeys.<constant>` in Dart, and run
`bash scripts/audit/check_i18n.sh` from the repository root.

### Inspect one request without the app

```python
import ctypes, json
lib = ctypes.CDLL("core/build/lib/libodecore.so")
lib.ode_solve.restype = ctypes.c_void_p
lib.ode_free.argtypes = [ctypes.c_void_p]
raw = lib.ode_solve(json.dumps({"mode": "ode", "input": "y' = y^2, y(0) = 1",
                                "lang": "en"}).encode())
out = json.loads(ctypes.string_at(raw).decode())
lib.ode_free(raw)
print(out["ok"], out["verified"], out["error_code"])
print(out["explicit_y"])
```

Always free the returned pointer with `ode_free`.

# Notebook Architecture
**Status:** implemented; the notebook is the free-form math workspace and every calculation goes through `calc_kernel`.
**Decision:** architecture **B** — kernel-first notebook with a Dart-side session, rich outputs, and persisted page 165 redirecting to the notebook (`kNotebookPage=263`).
## 1. Goals and non-goals
**Goals:** one free-form surface and one compute backend (`calc_kernel`; equations, expressions, derivatives, integrals, limits, matrices, probability, number theory, graph and ODE calls; no Python or second solver stack); kernel-first outputs preserving exact result, finite solutions, solution set, steps with `rule_id`, diagnostic code and suggested next actions; honest state where every output records the environment snapshot that produced it and changed definitions mark dependants stale; Jupyter/Colab familiarity (`In[n]`/`Out[n]`, Run all, per-cell errors, add/delete/clear, compact session strip); guided ODE/integral/matrix/statistics/topic workbenches remain the guided path.
**Non-goals:** no Python kernel, arbitrary code execution or scripting language; no native C++ session object or new C ABI (session is stateless, `env` per request); no separate free-form page (`universal_solver_page.dart` removed; persisted page ID 165 redirects to 263); no bundled study library (articles stay hosted separately).
## 2. Architecture
### 2.1 Layers
```
NotebookPage (view) ── intents: runCell, runAll, addCell, deleteCell, clearOutputs
  ▼
NotebookController (ChangeNotifier) ── owns NotebookDocument + NotebookSession + execution queue
  ├─► NotebookDocument (cells, sources, outputs, revisions)
  ├─► NotebookSession (committed definitions, execution order, counters, In/Out history)
  └─► KernelClient (one request → one KernelResult) ─► NativeEngine / calc_kernel_eval_json
```
The page never calls the engine directly; the controller never builds widgets; the document never stores `TextEditingController`/`FocusNode` (view-owned, keyed by cell ID).
### 2.2 File layout (`app/lib/src/features/notebook/`)
| File | Responsibility |
|---|---|
| `model/notebook_document.dart` | `NotebookDocument`, `NotebookCell`, `NotebookOutput`, revisions, JSON (de)serialization |
| `model/notebook_session.dart` | committed definitions, environment snapshots, `In`/`Out` history, dependency fingerprints |
| `model/kernel_result.dart` | `KernelResult`, `KernelStep`, strict kernel JSON parsing |
| `data/kernel_client.dart` | `KernelClient` interface and `NativeKernelClient` adapter over `NativeEngine` |
| `data/notebook_store.dart` | autosave, named saved documents, import/export envelope; `data/notebook_templates.dart` holds templates |
| `data/notebook_export.dart` / `notebook_export_saver.dart` | self-contained HTML report with print styles (plus markdown/LaTeX/text/JSON cell exports) and export destination/save handling |
| `controller/notebook_controller.dart` / `notebook_workspace.dart` | execution queue, run/run-all, stale rules, definition commit, deletion/undo; shared workspace state |
| `widgets/notebook_cell_card.dart` | one cell: prompt, editor, preview, chips, output |
| `widgets/notebook_result_view.dart` / `notebook_markdown.dart` | kernel-native output rendering; markdown subset renderer (markdown cells never execute) |
| `pages/notebook_page.dart` | thin view over the controller and shell-owned `NotebookWorkspace`; Home only hands expressions off to this destination and never embeds the notebook |
### 2.3 Data model
```dart
enum NotebookCellKind { code, markdown }
enum NotebookCellState { idle, queued, running, ok, error, stale, edited }
class NotebookDocument { final String schema; /* "infinit.notebook/1" */ final int revision; final List<NotebookCell> cells; final Map<String, Object?> metadata; }
class NotebookCell {
  final String id; // stable, unique, never reused
  final NotebookCellKind kind; final String source;
  final int sourceRevision; // revision at which source last changed
  final int? executionCount; // null before first execution
  final List<NotebookOutput> outputs; final NotebookCellState state;
  final EnvironmentStamp? producedUnder;
}
```
`NotebookOutput` is discriminated: `result` (a `KernelResult`), `definition` (committed `name`/params/display string), `error` (diagnostic code, message, failed source), `note` (local non-kernel text such as "removed from session").
Internal JSON mirrors nbformat naming where free:
```json
{"schema":"infinit.notebook/1","metadata":{},"cells":[{"id":"c1","cell_type":"code","source":"a := 3","execution_count":1,"outputs":[{"output_type":"definition","name":"a","params":[]}]}]}
```
Persistence uses one JSON envelope (`infinit.notebook-store/1`) holding working document + named saved list. Desktop paths: `$XDG_CONFIG_HOME/infinit/notebooks.json` or `%APPDATA%\infinit\notebooks.json`; Android reuses the `ir.infinit/settings` channel. Tests inject `MemoryNotebookStorage` and never write reader disk. Exported documents use `infinit.notebook/1`; import rejects unknown schemas. Untitled titles store an empty language-neutral name; current and legacy catalogue defaults render through `L10n.localizedPlaceholder`.
### 2.4 KernelResult
`KernelResult` preserves the kernel contract instead of projecting onto `SolveResult`:
```dart
class KernelResult {
  final bool ok; final String engine, action, kind, variable;
  final bool closedForm, numericOnly;
  final String resultExpr, resultLatex; final Object? resultIr;
  final List<String> finiteSolutions, finiteSolutionsLatex;
  final String solutionSet, diagnosticCode, error;
  final List<String> nextActions; final List<KernelStep> steps;
}
```
Parsing: `ok` only when envelope says so; strict-policy → explicit-numeric retry belongs to `KernelClient`, not the notebook. `finite_solutions` and `finite_solutions_latex` parse independently and align by index (missing LaTeX falls back to plain text). `next_actions` filters through `KernelClient.knownActions()` (`calc_kernel_actions_json` registry). `steps[].rule_id` is preserved for tests/diagnostics. Parse failure throws `KernelProtocolException`; controller renders it as an error output, never a blank success.
### 2.5 KernelClient
```dart
abstract class KernelClient {
  Future<KernelResult> evaluate(String expression, {String variable = 'x', String lang = 'en', SessionEnvironment env = SessionEnvironment.empty()});
  Map<String, dynamic>? parseHuman(String expression, {SessionEnvironment env = SessionEnvironment.empty()});
  Set<String> knownActions();
  Future<String?> formatLatex(String expression, {String lang = 'en'});
  Future<SampleResult?> sample(String expression, {String variable = 'x', double xmin = -10, double xmax = 10, Map<String, double> constants = const {}});
}
```
`NativeKernelClient` wraps the isolate call and retries `explicit_numeric` only when strict policy reports `exact.numeric_required`; it adds no C ABI. Non-document inputs route explicitly: bare differential equations (e.g. `sqrt(x) + y' = 0`) go to the same library's ODE entry preserving `type_id` (algebra would treat `y'` as a symbol); bare matrix literals or `det(<matrix literal>)` go to `linalg_det` preserving elimination steps.
Free-form PDEs use `mode: "pde"` with one `input` string and same optional `env`. `solvePDE` accepts subscript/Leibniz notation and comma/semicolon conditions, dispatching heat, wave, Laplace, separation, first-order and second-order classification forms; unsupported forms return stable errors such as `unsupported_form`, `degenerate_characteristics`, `bad_principal_part`, `bad_length`, `bad_sides`, `bad_profile` or `bad_environment`. The client recognizes `dsolve(...)`, `ode(...)`, `pde(...)` wrappers, explicit PDE derivative notation and ASCII/typographic ODE prime notation.
## 3. Execution semantics
### 3.1 Document and execution order
**Document order** is visual cell order; Run all uses it. **Execution order** is actual run order; definitions commit and `In[n]` counts follow it. A single-cell run appends to execution order and never re-sorts the document; its environment is the committed environment at request start, not a scan of cells above it.
### 3.2 Definitions
A cell is a definition when trimmed source matches `name := expression` or `name(param) := expression` (anchored whole-cell matcher). Multi-parameter functions are accepted; the kernel expands calls by simultaneous substitution. RHS must parse, may refer to earlier committed definitions, and self-reference is rejected before sending. Committing removes the name's previous contribution, appends the new entry in execution order, bumps environment version, writes a `definition` output and marks affected cells stale. Last committed definition of a name wins; the UI session strip shows the live set.
### 3.3 Non-definition execution
1. Snapshot current environment and version.
2. Send cell source with that snapshot.
3. On success store `result` output tagged with stamp and a new execution count.
4. On failure store `error` output tagged with same stamp; failed cell does not change the environment.
5. Non-definition cells never commit anything.
### 3.4 Staleness
An executed cell records the fingerprint of every name it read, including names reached through variable and function bodies. A cell is stale when a referenced definition changes or disappears; an unrelated definition does not invalidate it. A legacy environment-stamp fallback remains for documents without a dependency map. Dependants' auto-run is intentionally not automatic: the reader runs stale cells explicitly.
### 3.5 Editing, deleting and Run all
Editing bumps `document.revision` and `sourceRevision`; old output stays visible with a source-changed note until rerun. Editing a definition does not mutate the session until the new source runs. Deleting a definition removes its contribution and bumps environment version; dependants become stale. Undo restores cell and exact session fingerprint (undo stack cap 20). In-flight requests for a deleted cell are invalidated by its run token. Run all cancels in-flight requests, clears the session, resets counters, marks cells idle, then executes top-to-bottom in document order with fresh `In[1..n]`; a failed cell is an output, not a global abort. At most one kernel request runs at a time; manual runs during Run all are disabled. `restartSession`, `clearOutputs` and `deleteCell` bump the epoch; late responses whose token/epoch no longer matches are dropped. Native cancellation is best-effort. Session keeps append-only `In`/`Out` history capped at `maxHistory = 500` entries (oldest evicted; history is not persisted). `Out[n]` resolves against execution history before the kernel sees source; missing/empty reference is a cell error.
### 3.6 Session environment
Kernel `env` carries `variables` and `functions` (`params` plus `body`). `calc_kernel` expands it before human parsing so `f(2)` sees the body; malformed envelopes return `bad_environment`. The ODE workbench entry accepts the same optional `env` in request JSON and shares `calc_kernel::expandSessionEnvJson`; `expandSessionEnv` compiles variable regexes lazily.
## 4. Kernel contract and rendering
### 4.1 Request
`NativeKernelClient.evaluate` sends:
```json
{"expression":"<cell source>","action":"auto","mode":"strict_exact","x":"<variable>","env":{"variables":{"a":"3"},"functions":{"f":{"params":["x"],"body":"x^2 + a"}}}}
```
### 4.2 Response
Whole response parses into `KernelResult`. `NotebookResultView` renders in order: **Headline** (finite solutions if present, else `result_latex`/`result_expr`; numeric-only shows `≈` and note); **Solution set** (when non-empty, separately from root lists); **Steps** (collapsed `KernelStep` rows with title, LaTeX, note; `rule_id` tooltip/tests); **Diagnostics** (translated `error.<code>` when available else kernel message verbatim, plus nearby-example hint); **Next actions** chips from `next_actions`:
| Kernel action | Inserted source |
|---|---|
| `simplify` / `expand` / `factor` | `simplify(<expr>)` / `expand(<expr>)` / `factor(<expr>)` |
| `differentiate` / `integrate` | `diff(<expr>, <variable>)` / `integral(<expr>, <variable>)` |
| `solve` | `<expr> = 0` |
| anything else | no chip |
Chips insert a new cell below the current cell and run it; they never overwrite source the reader is reading. Result copy/explain actions use `notebook-result-copy`/`notebook-result-explain`; cell output copy uses `notebook-copy-output`.
## 5. UI and UX
Page has title/hint and toolbar: Run all (`notebook-run-all`, restart + run), Add cell, Restart session (confirmation required; sources/outputs stay but become stale) and Clear outputs; plus `notebook-add-math`/`notebook-add-note`, Variables (`notebook-variables`), File and `notebook-overflow`. A session strip lists committed names, values and defining cell. Markdown cells are editable/rendered but never execute. Each cell shows `In[n]`, state dot, monospace multiline editor, Ctrl/Cmd+Enter run, Shift+Enter run and focus next (adds cell on last), 350 ms debounced live preview, ambiguity chips, insertion templates (`∫`, `lim`, `d/dx`, `Σ`, `det`, `solve`), per-cell run/delete/clear/duplicate actions and result output. Outputs include `Out[n]`, result card, collapsed steps, next-action chips, error card with nearby example, definition output and stale banner with Run/Why. Every icon button has tooltip and semantics label; state has a text label, not only colour. Math stays LTR inside RTL pages. New UI keys go in all six catalogues (`en`, `fa`, `de`, `es`, `fr`, `ru`); parity/i18n guards enforce placeholders and fallback policy.
## 6. Testing
- **Unit:** document JSON round-trip; unique/reusable cell IDs; `KernelResult` field preservation and malformed-response exception; session commit order/redefinition/deletion/snapshot immutability and history cap; controller out-of-order runs; precise staleness; failed-cell no-commit; late-response discard; Run all counters; delete/undo fingerprint restore; `Out[n]` resolution; markdown non-execution; store/export round-trip and schema rejection; HTML escaping; native client `env` substitution.
- **Widget:** empty notebook/add cell; derivative run shows `Out[1]`; definition output + session strip; later cell using definition; error with nearby example; stale badge after edit; Run all `In[1..n]`; ambiguity chip; template insertion; page-165 redirect; notebook overflow/export/templates/saved/variables/result copy-explain actions.
- **Contract and audit:** C ABI unchanged; `check_i18n.sh`, `check_sources`, `check_routes`, `check_docs` pass; analyzer and test counts compared before/after with no silent regressions.
- **Performance:** previews are debounced and only the edited cell runs; a 50-cell notebook does not parse every cell per keystroke; Run all is sequential and responsive because kernel calls run in an isolate.
## 7. References
1. Jupyter messaging protocol v5.5 — <https://jupyter-client.readthedocs.io/en/latest/messaging.html>
2. nbformat v4 format — <https://nbformat.readthedocs.io/en/latest/format_description.html>
3. Pluto.jl reactivity — <https://plutojl.org/en/docs/reactivity/>
4. marimo reactivity — <https://docs.marimo.io/guides/reactivity/>
5. Rule et al., "Ten Simple Rules for Reproducible Research in Jupyter Notebooks", arXiv:1810.08055 — <https://arxiv.org/abs/1810.08055>

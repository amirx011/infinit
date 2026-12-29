# Notebook Architecture

**Status:** implemented; the notebook is the free-form math workspace and every
calculation goes through `calc_kernel`.
**Decision:** architecture **B** — kernel-first notebook with a Dart-side
session, rich outputs, and page 165 redirecting to the notebook.

---

## 1. Goals and non-goals

Goals:

- **One free-form surface, one compute backend.** Equations, expressions,
  derivatives, integrals, limits, matrices, probability, number theory, graph
  and ODE calls all go through `calc_kernel`; no Python or second solver stack.
- **Kernel-first outputs.** Preserve exact result, finite solutions, solution
  set, steps with `rule_id`, diagnostic code and suggested next actions.
- **Honest state.** Every output records the environment snapshot that
  produced it; changed definitions mark dependants stale instead of silently
  changing their meaning.
- **Jupyter/Colab familiarity.** `In[n]`/`Out[n]`, Run all, per-cell errors,
  add/delete/clear, and a compact session strip.
- **Guided workbenches stay.** ODE, integral, matrix, statistics and other
  topic workbenches remain the guided path.

Non-goals:

- No Python kernel, arbitrary code execution or scripting language.
- No native C++ session object or new C ABI entry point; the session is
  stateless (`env` per request).
- No separate free-form page: `universal_solver_page.dart` was removed and
  persisted page ID 165 redirects to the notebook (263).
- No bundled study library; study articles stay hosted separately.

---

## 2. Architecture

### 2.1 Layers

```
NotebookPage (view)
    │  intents: runCell, runAll, addCell, deleteCell, clearOutputs
    ▼
NotebookController (ChangeNotifier)
    │  owns NotebookDocument + NotebookSession + execution queue
    ├──────────────► NotebookDocument  (cells, sources, outputs, revisions)
    ├──────────────► NotebookSession   (committed definitions, execution order,
    │                                   counters, In/Out history)
    └──────────────► KernelClient      (one request → one KernelResult)
                            │
                            ▼
                     NativeEngine / calc_kernel_eval_json
```

The page never calls the engine directly. The controller never builds widgets.
The document never stores `TextEditingController` or `FocusNode`; those are
view-owned and keyed by cell ID.

### 2.2 File layout

All files live under `app/lib/src/features/notebook/`:

| File | Responsibility |
|---|---|
| `model/notebook_document.dart` | `NotebookDocument`, `NotebookCell`, `NotebookOutput`, revisions, JSON (de)serialization |
| `model/notebook_session.dart` | committed definitions, environment snapshots, `In`/`Out` history, dependency fingerprints |
| `model/kernel_result.dart` | `KernelResult`, `KernelStep`, strict parsing of the kernel JSON |
| `data/kernel_client.dart` | `KernelClient` interface and `NativeKernelClient` adapter over `NativeEngine` |
| `data/notebook_store.dart` | autosave, named saved documents, import/export envelope |
| `data/notebook_export.dart` | self-contained HTML report with print styles |
| `data/notebook_export_saver.dart` | export destination/save handling |
| `data/notebook_templates.dart` | notebook templates |
| `controller/notebook_controller.dart` | execution queue, run/run-all, stale rules, definition commit, deletion/undo |
| `controller/notebook_workspace.dart` | workspace state shared by the page |
| `widgets/notebook_cell_card.dart` | one cell: prompt, editor, preview, chips, output |
| `widgets/notebook_result_view.dart` | kernel-native output rendering |
| `widgets/notebook_markdown.dart` | markdown subset renderer; markdown cells never execute |
| `pages/notebook_page.dart` | thin view over the controller; also embedded on home |

### 2.3 Data model

```dart
enum NotebookCellKind { code, markdown }
enum NotebookCellState { idle, queued, running, ok, error, stale, edited }

class NotebookDocument {
  final String schema;          // "infinit.notebook/1"
  final int revision;           // bumped on any source/cell change
  final List<NotebookCell> cells;
  final Map<String, Object?> metadata;
}

class NotebookCell {
  final String id;              // stable, unique, never reused
  final NotebookCellKind kind;
  final String source;
  final int sourceRevision;     // revision at which source last changed
  final int? executionCount;    // null before the first execution
  final List<NotebookOutput> outputs;
  final NotebookCellState state;
  final EnvironmentStamp? producedUnder;
}
```

`NotebookOutput` is a discriminated output:

- `result` — a `KernelResult`;
- `definition` — committed `name` / parameter list and display string;
- `error` — diagnostic code, message and failed source;
- `note` — local, non-kernel text such as “removed from session”.

The internal JSON form mirrors nbformat naming where it is free:

```json
{
  "schema": "infinit.notebook/1",
  "metadata": {},
  "cells": [
    {
      "id": "c1",
      "cell_type": "code",
      "source": "a := 3",
      "execution_count": 1,
      "outputs": [
        { "output_type": "definition", "name": "a", "params": [] }
      ]
    }
  ]
}
```

Persistence uses one JSON envelope (`infinit.notebook-store/1`) with a working
document and named saved list. Desktop paths are
`$XDG_CONFIG_HOME/infinit/notebooks.json` or
`%APPDATA%\infinit\notebooks.json`; Android reuses the `ir.infinit/settings`
channel. Tests inject `MemoryNotebookStorage` and never write to the reader's
disk. Exported documents use `infinit.notebook/1`; import rejects unknown
schemas. Persisted localized default titles must render through
`L10n.localizedPlaceholder`.

### 2.4 KernelResult

`KernelResult` preserves the kernel contract instead of projecting onto
`SolveResult`:

```dart
class KernelResult {
  final bool ok;
  final String engine;
  final String action;
  final String kind;
  final String variable;
  final bool closedForm;
  final bool numericOnly;
  final String resultExpr;
  final String resultLatex;
  final Object? resultIr;
  final List<String> finiteSolutions;
  final List<String> finiteSolutionsLatex;
  final String solutionSet;
  final String diagnosticCode;
  final String error;
  final List<String> nextActions;
  final List<KernelStep> steps;
}
```

Parsing rules:

- `ok` is `true` only when the envelope says so. The strict-policy →
  explicit-numeric retry belongs to `KernelClient`, not the notebook.
- `finite_solutions` and `finite_solutions_latex` are parsed independently and
  aligned by index; a missing LaTeX entry falls back to plain text.
- `next_actions` is filtered through `KernelClient.knownActions()` (the
  `calc_kernel_actions_json` registry).
- `steps[].rule_id` is preserved for tests and diagnostics.
- A parse failure throws `KernelProtocolException`; the controller renders it
  as an error output, never a blank success.

### 2.5 KernelClient

```dart
abstract class KernelClient {
  Future<KernelResult> evaluate(
    String expression, {
    String variable = 'x',
    String lang = 'en',
    SessionEnvironment env = const SessionEnvironment.empty(),
  });

  Map<String, dynamic>? parseHuman(
    String expression, {
    SessionEnvironment env = const SessionEnvironment.empty(),
  });

  Set<String> knownActions();
}
```

`NativeKernelClient` wraps the isolate call and retries `explicit_numeric` only
when the strict policy reports `exact.numeric_required`. It adds no new C ABI.
Two non-document inputs are routed explicitly:

- a bare differential equation (for example `sqrt(x) + y' = 0`) goes to the
  same library's ODE entry, preserving `type_id`; the algebra entry would treat
  `y'` as a symbol;
- a bare matrix literal or `det(<matrix literal>)` goes to `linalg_det` so the
  elimination steps are preserved.

Free-form PDEs use `mode: "pde"` with one `input` string and the same optional
`env`. `solvePDE` accepts subscript/Leibniz notation and comma/semicolon
conditions, dispatching heat, wave, Laplace, separation, first-order and
second-order classification forms; unsupported forms return stable errors such
as `unsupported_form`, `degenerate_characteristics`, `bad_principal_part`,
`bad_length`, `bad_sides`, `bad_profile` or `bad_environment`. The notebook
client recognizes `dsolve(...)`, `ode(...)`, `pde(...)` wrappers, explicit PDE
derivative notation and ASCII/typographic ODE prime notation.

---

## 3. Execution semantics

### 3.1 Document and execution order

- **Document order** is visual cell order; “Run all” uses it.
- **Execution order** is the order cells actually ran; definitions commit and
  `In[n]` counts follow it.
- A single-cell run appends to execution order and never re-sorts the
  document. Its environment is the committed environment at request start,
  not a scan of cells above it.

### 3.2 Definitions

A cell is a definition when its trimmed source matches:

```
name := expression
name(param) := expression
```

The notebook accepts multi-parameter functions; the kernel expands calls by
simultaneous substitution. The right-hand side must parse, a definition may
refer to earlier committed definitions, and a self-reference is rejected before
sending the request. Committing a definition removes its previous
contribution, appends the new entry in execution order, bumps the environment
version, writes a `definition` output and marks affected cells stale. The last
committed definition of a name wins; the UI session strip shows the live set.

### 3.3 Non-definition execution

1. Snapshot the current environment and version.
2. Send the cell source with that snapshot.
3. On success store a `result` output tagged with the stamp and a new execution
   count.
4. On failure store an `error` output tagged with the same stamp; a failed
   cell does not change the environment.
5. A non-definition cell never commits anything; the definition matcher is
   anchored and whole-cell.

### 3.4 Staleness

An executed cell records the fingerprint of every name it read, including
names reached through variable and function bodies. A cell is stale when a
referenced definition changes or disappears; an unrelated definition does not
invalidate it. A legacy environment-stamp fallback remains for documents
without a dependency map. Dependants' auto-run is intentionally not automatic:
the reader runs the stale cell explicitly.

### 3.5 Editing, deleting and Run all

- Editing a cell bumps `document.revision` and `sourceRevision`; the old output
  stays visible with a source-changed note until the cell runs again. Editing a
  definition does not mutate the session until the new source runs.
- Deleting a definition removes its contribution and bumps the environment
  version; dependants become stale. Undo restores the cell and exact session
  fingerprint. In-flight requests for a deleted cell are invalidated by its run
  token.
- **Run all** cancels in-flight requests, clears the session, resets counters,
  marks cells idle, then executes top-to-bottom in document order with fresh
  `In[1..n]`. A failed cell is an output, not a global abort.
- At most one kernel request runs at a time; manual runs during Run all are
  disabled. `restartSession`, `clearOutputs` and `deleteCell` bump the epoch;
  late responses whose token/epoch no longer matches are dropped. Native
  cancellation is best-effort.
- The session keeps an append-only `In`/`Out` history. `Out[n]` resolves
  against execution history before the kernel sees source; a missing or empty
  reference is a cell error. History is not persisted.

### 3.6 Session environment

The kernel receives an `env` object with `variables` and `functions`
(`params` plus `body`). `calc_kernel` expands it before human parsing, so
`f(2)` sees the body; malformed envelopes return `bad_environment`. The ODE
workbench entry accepts the same optional `env` in its existing request JSON
and shares `calc_kernel::expandSessionEnvJson`. `expandSessionEnv` compiles
variable regexes lazily.

---

## 4. Kernel contract and rendering

### 4.1 Request

`NativeKernelClient.evaluate` sends:

```json
{
  "expression": "<cell source>",
  "action": "auto",
  "mode": "strict_exact",
  "x": "<variable>",
  "env": {
    "variables": { "a": "3" },
    "functions": { "f": { "params": ["x"], "body": "x^2 + a" } }
  }
}
```

### 4.2 Response

The whole response is parsed into `KernelResult`. `NotebookResultView` renders,
in order:

1. **Headline** — finite solutions if present, otherwise `result_latex` /
   `result_expr`; numeric-only answers show `≈` and a numeric note.
2. **Solution set** — when non-empty, rendered separately because a set is not
   a list of roots.
3. **Steps** — collapsed `KernelStep` rows with title, LaTeX and note;
   `rule_id` remains available as tooltip and to tests.
4. **Diagnostics** — translated `error.<code>` when available, otherwise the
   kernel message verbatim, plus the nearby-example hint.
5. **Next actions** — chips built from `next_actions`:

| Kernel action | Inserted source |
|---|---|
| `simplify` | `simplify(<expr>)` |
| `expand` | `expand(<expr>)` |
| `factor` | `factor(<expr>)` |
| `differentiate` | `diff(<expr>, <variable>)` |
| `integrate` | `integral(<expr>, <variable>)` |
| `solve` | `<expr> = 0` |
| anything else | no chip |

Chips insert a new cell below the current cell and run it; they do not
overwrite the source the reader is reading.

---

## 5. UI and UX

- The page has a title/hint and toolbar: Run all (restart + run), Add cell,
  Restart session (confirmation required; sources/outputs stay but become
  stale) and Clear outputs. A session strip lists committed names, values and
  defining cell. Markdown cells are editable/rendered but never execute.
- Each cell shows `In[n]`, state dot, monospace multiline editor, Ctrl/Cmd+Enter
  run, Shift+Enter run and focus next, 350 ms debounced live preview,
  ambiguity chips, insertion templates (`∫`, `lim`, `d/dx`, `Σ`, `det`,
  `solve`), per-cell run/delete/clear/duplicate actions and result output.
- Outputs include `Out[n]`, result card, collapsed steps, next-action chips,
  error card with nearby example, definition output and stale banner with Run
  / Why.
- Every icon button has tooltip and semantics label; state has a text label,
  not only colour. Math stays LTR inside RTL pages. New UI keys live in all six
  catalogues (`en`, `fa`, `de`, `es`, `fr`, `ru`); the parity/i18n guards
  enforce placeholders and fallback policy.

---

## 6. Testing

- **Unit:** document JSON round-trip, unique/reusable cell IDs,
  `KernelResult` field preservation and malformed-response exception,
  session commit order/redefinition/deletion/snapshot immutability, controller
  out-of-order runs, precise staleness, failed-cell no-commit, late-response
  discard, Run all counters, delete/undo fingerprint restore, `Out[n]`
  resolution, markdown non-execution, store/export round-trip and schema
  rejection, HTML escaping, native client `env` substitution.
- **Widget:** empty notebook/add cell, run derivative and see `Out[1]`,
  definition output and session strip, later cell using definition, error with
  nearby example, stale badge after edit, Run all `In[1..n]`, ambiguity chip,
  template insertion, page-165 redirect.
- **Contract and audit:** C ABI unchanged; `check_i18n.sh`, `check_sources`,
  `check_routes` and `check_docs` pass; analyzer and test counts compared
  before/after with no silent regressions.
- **Performance:** previews are debounced and only the edited cell runs; a
  50-cell notebook does not parse every cell per keystroke; Run all is
  sequential and responsive because kernel calls run in an isolate.

---

## 7. References

1. Jupyter messaging protocol v5.5 —
   <https://jupyter-client.readthedocs.io/en/latest/messaging.html>
2. nbformat v4 format —
   <https://nbformat.readthedocs.io/en/latest/format_description.html>
3. Pluto.jl reactivity — <https://plutojl.org/en/docs/reactivity/>
4. marimo reactivity — <https://docs.marimo.io/guides/reactivity/>
5. Rule et al., “Ten Simple Rules for Reproducible Research in Jupyter
   Notebooks”, arXiv:1810.08055 — <https://arxiv.org/abs/1810.08055>

# Notebook Architecture

**Status:** approved design; Phase 1, Phase 2 and Phase 3 implemented
**Date:** 2026-12-15
**Scope:** the math notebook becomes the flagship free-form workspace; every
calculation is delegated to `calc_kernel`.
**Decision:** architecture **B** — a kernel-first notebook with a Dart-side
session, rich outputs, and the retirement of the separate “Solve anything”
page.

---

## 1. Why this document exists

The notebook is already connected to the exact kernel: `NotebookPage` calls
`NativeEngine.solveAnythingAsync`, which reaches `calc_kernel_eval_json`
through the C ABI. The weakness is not the connection. It is the execution
model:

- a cell stores a single `SolveResult?`, so the kernel's `solution_set`,
  `next_actions`, `action`, `rule_id` and `numeric_only` semantics are
  discarded before the UI sees them;
- the environment for a cell is built from **document order above the cell**,
  not from the order in which cells actually ran;
- editing an earlier cell silently changes the meaning of later cells, while
  their already-rendered answers still look current;
- there is no session object, so a re-run cannot invalidate dependants,
  “Run all” cannot reset state deliberately, and there is no honest place to
  keep `In[n]`/`Out[n]` history.

This document defines the target architecture, the execution semantics, the
kernel contract, the UI contract, the removal plan, and the implementation
phases before any code is changed.

---

## 2. Goals

1. **One free-form surface, one compute backend.** The notebook accepts
   equations, expressions, derivatives, integrals, limits, matrices,
   probability, number theory, graph and ODE calls. Every mathematical
   evaluation goes through `calc_kernel`; no Python, no embedded interpreter,
   no second solver stack.
2. **Kernel-first outputs.** The notebook renders the kernel response itself,
   preserving every field that matters to a reader: exact result, finite
   solutions, solution set, steps with `rule_id`, diagnostic code, and
   suggested next actions.
3. **Honest state.** A rendered answer always corresponds to a known
   environment snapshot. When a definition changes, dependants are marked
   stale rather than silently lying.
4. **Jupyter/Colab familiarity.** `In[n]`/`Out[n]`, Ctrl/Cmd+Enter, Run all,
   per-cell errors, add/delete/clear. The reader should not need a manual.
5. **Preserve the good parts of “Solve anything”.** Live LaTeX preview,
   ambiguity correction chips (`1/2x`), insertion templates (`∫`, `lim`,
   `d/dx`, `Σ`, `det`, `solve`), a nearby valid example on error, and
   follow-up action chips.
6. **Guided workbenches stay.** ODE, integral, matrix, statistics and the
   other topic workbenches remain the guided path. The notebook is the
   free-form path.
7. **No page-ID breakage.** `kUniversalSolverPage = 165` is persisted in
   settings and favourites. It stays defined and redirects to the notebook.
8. **No C ABI change in this phase.** Session state lives in Dart. A native
   session is a later, separately approved phase.

## 3. Non-goals

- No Python kernel, no arbitrary code execution, no scripting language.
- No multi-user or collaborative editing.
- No native C++ session object, no new C ABI entry point in Phase 1.
- No release, packaging, signing or store build as part of this work.
- No rewrite of `result_view.dart`, `navigation.dart`, `settings_page.dart`,
  `native_engine.dart`, `scan_flow_page.dart` or `board_page.dart` beyond the
  minimal edits this plan requires. (`result_view.dart` was later decomposed
  into focused part files on 2026-12-26; `navigation.dart` stays unified.)
- No change to the `TopicSpec` catalogue in `topic_catalog.dart`. It was later
  split into domain part maps on 2026-12-26; the single-literal compile-time
  duplicate-key check is replaced by `app/test/topic_catalog_integrity_test.dart`,
  which asserts part-length sums and baseline key order.

---

## 4. Current-state audit

### 4.1 Notebook page

`app/lib/src/features/notebook/pages/notebook_page.dart` (527 lines) owns both
model and view:

- `NotebookCell` is a UI object: `TextEditingController`, `FocusNode`,
  `SolveResult? result`, `definitionNote`, `error`, `busy`, `executionCount`,
  `runToken`.
- `_environmentBefore(index)` scans the text of every cell above `index`.
  Consequences:
  - a cell moved with the keyboard changes the environment of every cell
    below it without re-running them;
  - a cell run out of order uses definitions that may never have executed;
  - editing a definition above a cell changes that cell's future run but does
    not mark its current answer stale.
- `Run all` rebuilds the environment from scratch top-to-bottom, which is the
  right intent but is implemented as a second copy of the execution loop.
- There is no document object, no output list, no per-cell source revision,
  no session history, and no place to put markdown cells or later export.
- The output pane is `ResultView`, fed by `SolveResult`. That renderer is
  designed for the guided workbenches and cannot show `solution_set`,
  `next_actions`, `rule_id` or the kernel's own diagnostic vocabulary.

### 4.2 Universal solver

`app/lib/src/shared/workbenches/universal_solver_page.dart` (862 lines) is a
second free-form surface. It has valuable UX that must survive:

- a 350 ms debounced `parseHumanSync` + `mode: "format"` preview;
- ambiguity chips that replace `1/2x` with `1/(2*x)` or `(1/2)x`;
- templates that insert a document call and place the caret inside it;
- a nearby-example hint on parse failure;
- follow-up chips (`factor`, `expand`, `diff`, `integral`, `= 0`).

It also duplicates routing knowledge (`_isKernelCall`, `_looksLikeMatrix`,
limit/derivative/integral regexes) that the kernel already owns. Keeping it
means two free-form surfaces with drifting behaviour. It will be removed and
its UX ported into cells.

### 4.3 Engine projection

`app/lib/src/engine/native_engine.dart`:

- `solveAnythingAsync` sends `action: "auto"`, `mode: "strict_exact"`, and
  retries `explicit_numeric` only when the strict policy withheld a numeric
  answer. That policy is correct and stays.
- `_kernelResult` projects the kernel JSON onto `SolveResult`. The projection
  drops `solution_set`, `next_actions`, `action`, `rule_id`, the original
  `finite_solutions` vs `finite_solutions_latex` alignment, and the exact
  meaning of `numeric_only`. It also invents an `equation`/`expression` type
  from the presence of roots.
- `parseHumanSync` and `kernelActionNames` are available and are the right
  primitives for preview, ambiguity chips and the action allow-list.

### 4.4 Kernel output contract

`core/calc_kernel/src/kernel/kernel.cpp` emits:

```json
{
  "ok": true,
  "engine": "calc_kernel/2",
  "action": "integral",
  "variable": "x",
  "closed_form": true,
  "numeric_only": false,
  "result_expr": "x^3/3",
  "result_latex": "\\frac{x^{3}}{3}",
  "result_ir": { "...": "..." },
  "finite_solutions": [],
  "finite_solutions_latex": [],
  "solution_set": "",
  "diagnostic_code": "",
  "next_actions": ["differentiate", "simplify", "factor"],
  "steps": [
    {
      "title": "Antiderivative",
      "latex": "\\frac{x^{3}}{3}",
      "note": "",
      "rule": "integral.exact",
      "rule_id": "integral.exact"
    }
  ],
  "kind": "integral"
}
```

Every request may carry an `env` object:

```json
{
  "env": {
    "variables": { "a": "3", "b": "a + 1" },
    "functions": { "f": { "params": ["x"], "body": "x^2 + a" } }
  }
}
```

`calc_kernel` expands `env` before human parsing, so `f(2)` sees the body.
Functions may declare one or more parameters (`f(x, y) := x^2 + y^2`), and
calls are split on top-level commas before simultaneous substitution.
`detail::sessionEnvFromJson` rejects functions without parameters or bodies.

Two inputs are not document calls and cannot rely on `action: "auto"`:

- a bare differential equation such as `sqrt(x) + y' = 0` is parsed by the
  algebra entry as an expression in a symbol named `y'`, which can yield a
  plausible but wrong root set. It is sent to the same library's ODE entry.
- a bare matrix literal such as `[[1, 2], [3, 4]]` is not an expression; it is
  normalized and sent to `linalg_det`.

`NativeKernelClient` projects both `SolveResult`s into `KernelResult`; the ODE
path keeps `type_id` (for example `linear`) so the result can show the family
label the reader saw before the page merge. A direct kernel response keeps the
untouched JSON contract above.

The ODE entry accepts the same optional `env` object as the kernel, expanded
before classification by the shared `calc_kernel::expandSessionEnvJson`
helper. With `a := 2` defined, `y' = a*y` now solves as `ln|y| = 2x + C`; a
function such as `f(x) := 2x + 1` is substituted as well. This
is an additive field on the existing `ode_solve` request JSON, not a new C
ABI entry point; a malformed envelope is rejected with `bad_environment`
instead of silently keeping session names symbolic.

Free-form partial differential equations use the same request JSON with
`mode: "pde"` and one `input` string (plus the same optional `env`). The
front-end lives in the exact C++ engine (`solvePDE`); the app does not parse
PDE notation itself. It accepts subscript notation (`u_t`, `u_xx`, `u_xy`,
`u_{xx}`), partial and Leibniz notation (`∂²u/∂x²`, `∂²u/∂x∂y`, `du/dx`,
`d²u/dx²`), equations followed by comma- or semicolon-separated conditions
(`u(x,0)=sin(x)`, `u(0,t)=u(L,t)=0`, `u_t(x,0)=0`, `u(x,pi)=sin(x)`), and
dispatches constant-coefficient forms to the existing PDE workbenches:

- heat `u_t = alpha u_xx` with zero end values in `x`;
- wave `u_tt = a^2 u_xx` with zero end values and zero initial velocity;
- Laplace `u_xx + u_yy = 0` on a rectangle with three zero sides and top data;
- general separation `A u_xx + C u_yy = 0` with zero `x` end values;
- first-order `a u_x + b u_y = c u + d` with data on `y = 0`, mapped to
  `(x, t)` when the equation is written in time;
- second-order classification for the general discriminant
  `A u_xx + B u_xy + C u_yy + D u_x + E u_y + F u = 0`.

Examples that solve in the notebook:

```text
u_t = 4*u_xx, u(x,0)=sin(2*x), u(0,t)=u(pi,t)=0
∂u/∂t = ∂²u/∂x², u(x,0)=sin(pi*x), u(0,t)=u(1,t)=0
u_tt = 4*u_xx, u(x,0)=sin(3*x), u_t(x,0)=0, u(0,t)=u(L,t)=0
u_xx + u_yy = 0, u(0,y)=0, u(pi,y)=0, u(x,0)=0, u(x,pi)=sin(x)
u_xx + u_yy = 0, u(0,y)=0, u(L,y)=0, u(x,0)=0, u(x,pi)=sin(pi*x/L)
2*u_xx + u_yy = 0, u(0,y)=0, u(pi,y)=0
u_x + u_y = 2, u(x,0)=sin(x)
u_t + 2*u_x = 0, u(x,0)=sin(x)
u_x + u_y = u + 1, u(x,0)=x
u_xx + 4*u_xy + 4*u_yy = 0
```

Nonlinear, variable-coefficient, higher-order, nonzero homogeneous-data and
unsupported-condition forms are refused with the existing stable error codes
(`unsupported_form`, `degenerate_characteristics`, `bad_principal_part`,
`bad_length`, `bad_sides`, `bad_profile`, `bad_environment`) instead of a
guessed answer. Results use mode `pde` and carry `type_id` plus the same
localized proof steps (`title_key` / `note_key` / `params` / `note_math`).
The notebook renders those keys with `LocalizedSentence`; raw legacy steps
fall back to `MathText`. The kernel also registers a `pde(...)` document call,
and `dsolve(...)` / `ode(...)` calls keep all comma-separated initial
conditions instead of dropping arguments after the first.

The notebook client recognizes wrappers (`dsolve(...)`, `ode(...)`,
`pde(...)`), explicit PDE derivative notation, and ODE derivative notation
(ASCII and typographic primes, `y^(n)`, `y⁽ⁿ⁾`, `dy/dx`, `d²y/dx²`). Wrapper
contents are unwrapped without losing condition clauses; malformed wrappers
stay on the kernel path so the parser reports the error. Typographic prime and
superscript-order normalization happens in the exact parser, so both notebook
and guided workbenches accept the same notation.

---

## 5. Research snapshot

The design borrows proven parts of existing notebook systems and rejects the
parts that are known to hurt reproducibility.

### 5.1 Jupyter messaging protocol

The Jupyter messaging specification (version 5.5) separates channels:
**shell** for requests, **IOPub** for broadcasts, **stdin** for kernel prompts,
**control** for shutdown/interrupt/debug, and **heartbeat** for liveness. An
`execute_request` is followed by `status: busy`, zero or more output messages,
an `execute_reply`, and `status: idle`. Output types include `stream`,
`display_data`, `execute_result` and `error`. A single monotonic
`execution_count` drives `In[n]` and `Out[n]`.
Source: <https://jupyter-client.readthedocs.io/en/latest/messaging.html>
(accessed 2026-12-15).

**Adopted:** execution counters, explicit output kinds, busy/idle cell state,
a distinct error output, and the separation between “request an execution”
and “render its outputs”.
**Not adopted:** ZeroMQ, five sockets, and a process boundary. The kernel is
an in-process C ABI call behind an isolate; the notebook does not need a wire
protocol to be honest about state.

### 5.2 nbformat v4

The notebook file format is a JSON document with `metadata`, `nbformat`,
`nbformat_minor` and `cells`. Cell types are `code`, `markdown` and `raw`.
Code cells carry `execution_count` (integer or null), `source` and `outputs`.
Outputs are `stream`, `display_data`, `execute_result` or `error`. Since
schema 4.5 every cell has a unique `id` of 1–64 characters from
`[A-Za-z0-9_-]`.
Source: <https://nbformat.readthedocs.io/en/latest/format_description.html>
(accessed 2026-12-15).

**Adopted:** stable cell IDs, a document object with a schema version,
code-cell `source`/`execution_count`/`outputs`, and output kinds that map
cleanly to the kernel response.
**Deferred:** on-disk `.ipynb` compatibility. The internal model is designed
so an exporter can be added without changing execution semantics, but Phase 1
does not save or export.

### 5.3 Jupyter architecture

Jupyter separates the frontend, the server and the kernel. The kernel knows
nothing about the notebook document; the frontend owns the document and asks
the kernel to execute a string in a namespace.
Source: the messaging document above, introduction and channel description.

**Adopted:** the document and the session are separate objects. The kernel
receives one expression plus an environment; it never receives the notebook.
This keeps the C ABI stable and makes the session testable in Dart.

### 5.4 Pluto.jl reactivity

Pluto builds a dependency graph from the syntax tree of each cell, not from
the order on the page. Editing or running a cell re-runs its dependants.
Global variables are deleted when their definition is removed, and two cells
may not define the same global.
Source: <https://plutojl.org/en/docs/reactivity/> (accessed 2026-12-15).

**Adopted:** the document is the source of truth for definitions; deleting a
definition cell removes its contribution and invalidates dependants; the
notebook never keeps a ghost variable that no visible cell defines.
**Not adopted in Phase 1:** automatic re-execution of dependants. The kernel
calls are exact but not free, and automatic cascades make an expensive
integral run on every keystroke. Phase 1 marks stale and offers “Run stale”;
Phase 2 may add opt-in auto-run.

### 5.5 marimo reactivity

marimo statically computes each cell's references and definitions, forms a
DAG, and executes in dependency order rather than page order. It marks cells
stale instead of pretending they are current, deletes a cell's variables when
the cell is deleted, does not track mutations, requires unique global
definitions, and supports interruption.
Source: <https://docs.marimo.io/guides/reactivity/> (accessed 2026-12-15).

**Adopted:** stale is a first-class cell state; deleting a definition removes
its variables; “Run all” is a deterministic fresh run.
**Deferred:** static free-variable analysis of math expressions. The kernel's
grammar is not Python, and a wrong dependency scan is worse than a
conservative one. Phase 1 uses environment-version snapshots (Section 7.4);
Phase 2 can add a small free-variable scanner once the grammar is explicit.

### 5.6 Reproducibility

Rule et al., “Ten Simple Rules for Reproducible Research in Jupyter
Notebooks” (arXiv:1810.08055), documents the cost of hidden execution state
and out-of-order execution, and recommends restart-and-run-all before
publication.
Source: <https://arxiv.org/abs/1810.08055> (accessed 2026-12-15).

**Adopted:** “Run all” means restart the Dart session and run in document
order; the UI states which cells are stale; a cell's output records the
environment version it was produced under.

---

## 6. Chosen architecture

### 6.1 Layers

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

### 6.2 File layout

New files under `app/lib/src/features/notebook/`:

| File | Responsibility |
|---|---|
| `model/notebook_document.dart` | `NotebookDocument`, `NotebookCell`, `NotebookOutput`, revisions, JSON (de)serialization |
| `model/notebook_session.dart` | `NotebookSession`, committed definitions, environment snapshots, `In`/`Out` history |
| `model/kernel_result.dart` | `KernelResult`, `KernelStep`, strict parsing of the kernel JSON |
| `data/kernel_client.dart` | `KernelClient` interface + `NativeKernelClient` adapter over `NativeEngine` |
| `controller/notebook_controller.dart` | execution queue, run/run-all, stale rules, definition commit, deletion |
| `widgets/notebook_cell_card.dart` | one cell: prompt, editor, preview, chips, output |
| `widgets/notebook_result_view.dart` | kernel-native output rendering |
| `widgets/notebook_toolbar.dart` | Run all, Add, Restart, Clear |
| `pages/notebook_page.dart` | thin view over the controller |

`universal_solver_page.dart` is deleted after its UX is ported.

### 6.3 Data model

```dart
enum NotebookCellKind { code, markdown } // markdown reserved for Phase 2

enum NotebookCellState { idle, queued, running, ok, error, stale, edited }

class NotebookDocument {
  final String schema;          // "infinit.notebook/1"
  final int revision;           // bumped on any source/cell change
  final List<NotebookCell> cells;
  final Map<String, Object?> metadata;
}

class NotebookCell {
  final String id;              // "c1", stable, unique, never reused
  final NotebookCellKind kind;
  final String source;
  final int sourceRevision;     // revision at which source last changed
  final int? executionCount;    // null before the first execution
  final List<NotebookOutput> outputs;
  final NotebookCellState state;
  final EnvironmentStamp? producedUnder;
}
```

`NotebookOutput` is a sealed-ish union with a `kind` discriminator:

- `result` — a `KernelResult` (`execute_result` analogue);
- `definition` — the committed `name` / parameter list and a display string;
- `error` — diagnostic code, message, and the source that failed;
- `note` — local, non-kernel text (for example “removed from session”).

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

### 6.4 KernelResult

`KernelResult` is the notebook's result type. It preserves the kernel
contract exactly and does not pretend to be a `SolveResult`:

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
  final String error;              // kernel `error`, when present
  final List<String> nextActions;
  final List<KernelStep> steps;
}

class KernelStep {
  final String title;
  final String latex;
  final String note;
  final String rule;              // kernel `rule_id`
}
```

Parsing rules:

- `ok` is `true` only when the envelope says so. The strict-policy →
  explicit-numeric retry belongs to `KernelClient`, not to the notebook.
- `finite_solutions` and `finite_solutions_latex` are parsed independently and
  aligned by index in the renderer; a missing LaTeX entry falls back to the
  plain entry.
- `next_actions` is filtered through `KernelClient.knownActions()` (the
  `calc_kernel_actions_json` registry) so an old library cannot advertise an
  action the UI cannot build.
- `steps[].rule_id` is preserved for tests and diagnostics. The UI may show
  the reader-friendly `title`, but never discards the rule.
- A parse failure throws `KernelProtocolException`; the controller renders it
  as an error output, never as a blank success.

### 6.5 KernelClient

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

`NativeKernelClient` wraps the existing isolate call and the strict →
explicit-numeric retry. It adds no new C ABI. `FakeKernelClient` in tests
returns scripted results and records requests, so controller semantics are
tested without a native library.

`SessionEnvironment` is the typed form of the kernel `env` object:

```dart
class SessionEnvironment {
  final Map<String, String> variables;
  final Map<String, FunctionDefinition> functions;
}

class FunctionDefinition {
  final String parameter; // exactly one
  final String body;
}
```

---

## 7. Execution semantics

### 7.1 The two orders

- **Document order** is the visual order of cells. It is what “Run all” uses.
- **Execution order** is the order in which cells actually ran. It is what the
  session uses to commit definitions and to display `In[n]`.

A single-cell run appends to the execution order. It never re-sorts the
document. The environment for a run is the committed environment at the
moment the request starts, not a scan of the cells above it.

### 7.2 Definitions

A cell is a definition when its trimmed source matches one of:

```
name := expression
name(param) := expression
```

The client currently recognizes `[A-Za-z]\w*` for the name and parameter.
Phase 1 keeps that rule and adds validation:

- the right-hand side must parse (`parseHuman`), otherwise the cell gets an
  error output and nothing is committed;
- the parameter list must contain exactly one identifier;
- a definition may refer to earlier committed definitions; the kernel expands
  them in order;
- a definition may not refer to itself. The kernel's expansion is not a
  recursive evaluator, so a self-reference must surface as an error rather
  than loop. The client rejects `name` appearing free in its own body before
  sending the request. (A full acyclicity check across definitions belongs to
  Phase 2.)

Committing a definition:

1. remove the previous contribution of this cell, if any;
2. insert the new `(name, value)` or `(name, parameter, body)` at the end of
   the execution order;
3. bump the session environment version;
4. write a `definition` output with the new execution count;
5. mark affected cells stale (Section 7.4).

The last committed definition of a name wins. The UI shows one line per
committed name in a small “session” strip so the reader can see what is
actually live, not what the document appears to say.

### 7.3 Non-definition execution

1. Snapshot the current environment and its version.
2. Send the cell source with that snapshot.
3. On success, store a `result` output tagged with the snapshot stamp and a
   new execution count.
4. On failure, store an `error` output tagged with the same stamp. A failed
   cell does not change the environment.
5. A non-definition cell never commits anything, even if its text contains
   `:=` inside a string or a matrix row (the definition matcher is anchored
   and whole-cell).

### 7.4 Stale rules (Phase 1)

Because the notebook does not yet statically know which names a cell reads,
staleness is based on an **environment stamp**:

```dart
class EnvironmentStamp {
  final int version;             // session environment version
  final String digest;           // stable hash of variables + functions
}
```

Every completed output records the stamp it was produced under. A cell is
`stale` when:

- it has a result output, and
- the current environment digest differs from the output's digest.

This is conservative: changing an unrelated definition also marks later
cells stale. That is the honest trade-off. It is better to offer an
unnecessary re-run than to show an answer computed with a definition that no
longer exists.

The UI shows a “Stale” badge and a per-cell “Run” action. It does not
auto-run in Phase 1.

Phase 2 refinement: scan each source for free identifiers using the kernel's
parser, store the referenced set, and mark only cells that reference a
changed name. Until that scanner exists, the conservative rule is the
contract.

### 7.5 Editing

- Editing a cell bumps `document.revision` and the cell's `sourceRevision`.
- The cell state becomes `edited` if it had outputs; the old output stays on
  screen with a “source changed” note until the cell runs again.
- Editing does **not** mutate the session. This mirrors a real kernel: the
  text on screen and the state in the kernel are different things until you
  press Run. The difference is that the UI says so.
- If a definition cell is edited, its old definition stays committed until
  the new source runs. The “session” strip continues to show the old value.
  Running the cell replaces the contribution atomically.

### 7.6 Deleting a cell

Deleting a definition cell removes its contribution from the session and
bumps the environment version, because the document is the source of truth
(the Pluto/marimo rule). Dependants become stale. A snackbar reports
“Removed N definitions; M cells marked stale” with an Undo action that
restores the cell and the session entry.

Deleting a non-definition cell only removes its output. In-flight requests
for a deleted cell are invalidated by bumping the cell's run token.

### 7.7 Run all

“Run all” means **restart the Dart session and run in document order**:

1. cancel and invalidate every in-flight request;
2. clear the session environment, execution order and counters;
3. mark every cell idle;
4. execute cells top-to-bottom, carrying definitions forward;
5. assign fresh `In[1]..In[n]` numbers in document order;
6. leave cells after a failed cell runnable, but do not stop the run: the
   failure is an output, not a global abort. (A future “stop on error” toggle
   can change this; it is not Phase 1.)

This matches “Restart & Run All” in Jupyter and the reproducibility guidance.
A plain single-cell run keeps the counter increasing.

### 7.8 Concurrency and cancellation

- One notebook executes at most one kernel request at a time. Manual runs
  during “Run all” are disabled, not queued, in Phase 1.
- Every cell has a monotonically increasing `runToken`. A response whose
  token no longer matches is dropped.
- `restartSession`, `clearOutputs` and `deleteCell` bump the notebook epoch;
  every in-flight request checks the epoch before committing.
- Cancellation is best-effort at the Dart level. The native call may still
  finish; its result is discarded. There is no native interrupt in Phase 1.

### 7.9 History

The session keeps an append-only `In`/`Out` log:

```dart
class NotebookHistoryEntry {
  final int executionCount;
  final String cellId;
  final String source;
  final KernelResult? result;
  final String? error;
}
```

Phase 1 uses it for the `Out[n]` badge and tests. Phase 2 can expose an
`Out[n]` reference in a later cell (`Out[3]`) and an execution history panel.
The log is not persisted in Phase 1.

---

## 8. Kernel contract and mapping

### 8.1 Request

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

Only the strict-policy diagnostic (`exact.numeric_required`, as detected by
`NativeEngine._blockedByStrictPolicy`) triggers the explicit-numeric retry.
Parse errors are not retried.

### 8.2 Response

The whole response is parsed into `KernelResult`. The notebook does not go
through `SolveResult`.

### 8.3 Rendering

`NotebookResultView` renders, in order:

1. **Headline** — finite solutions if present (`x = -2, 2`), otherwise
   `result_latex` / `result_expr`. A numeric-only answer is shown with `≈`
   and a “numeric” note.
2. **Solution set** — when `solution_set` is non-empty, it is shown as its own
   math row, because a set answer (`(-∞, 1) ∪ (2, ∞)`) is not the same thing
   as a list of roots.
3. **Steps** — a collapsed list of `KernelStep` rows. Each row shows `title`,
   `latex` and `note`; `rule_id` is available as a tooltip and to tests.
4. **Diagnostics** — when `ok` is false, the diagnostic code is translated if
   a key exists (`error.<code>`), otherwise the kernel message is shown
   verbatim. The nearby-example hint is offered here.
5. **Next actions** — chips built from `next_actions`, using the current
   result expression as the argument.

### 8.4 Next-action mapping

| Kernel action | Inserted source |
|---|---|
| `simplify` | `simplify(<expr>)` |
| `expand` | `expand(<expr>)` |
| `factor` | `factor(<expr>)` |
| `differentiate` | `diff(<expr>, <variable>)` |
| `integrate` | `integral(<expr>, <variable>)` |
| `solve` | `<expr> = 0` |
| anything else | no chip (do not invent a template) |

`<expr>` is the headline result expression, stripped of a redundant outer
call by the same top-level argument logic the universal solver used. Chips
insert a new cell below the current one and run it, rather than overwriting
the source of the cell the reader is reading.

---

## 9. UI and UX

### 9.1 Page

- Title “Notebook”, one-line hint, and a toolbar:
  - **Run all** (restart + run);
  - **Add cell**;
  - **Restart session** (clear environment, keep sources and outputs but mark
    them stale; destructive, so a confirmation is required);
  - **Clear outputs**.
- A compact session strip under the toolbar lists committed names, their
  values, and their defining cell. It is the visible answer to “what is
  actually in the kernel right now?”.
- Cells are separated by 12 dp; the page is a single scroll view; the last
  cell ends with an “Add cell” button.

### 9.2 Cell

- Left prompt gutter: `In [n]` or `In [ ]`, plus a state dot (idle, running,
  ok, error, stale, edited).
- Editor: plain monospace `TextField` in Phase 1, LTR, multi-line, with
  `Ctrl/Cmd+Enter` to run and `Shift+Enter` to run and focus the next cell.
  The structured 2D editor can be added later; it must write the same plain
  source, exactly as `MathEditorField` does today.
- Live preview: 350 ms debounce, `parseHumanSync` for canonical form and
  ambiguities, `mode: "format"` for display LaTeX. A preview never blocks
  typing and never runs the solver.
- Ambiguity chips: “Did you mean” plus the parser's `label_latex` options;
  tapping replaces the source and runs the cell.
- Templates: a compact row of `∫`, `lim`, `d/dx`, `Σ`, `det`, `solve` that
  inserts a document call and places the caret inside the first argument,
  reusing the universal solver's `insert`/`back` offsets.
- Per-cell actions: Run, Delete, and a menu with Duplicate (Phase 2), Clear
  output, and “Insert example”.
- Empty new cell: hint text and a single nearby example, not a wall of
  examples. The examples list belongs to the empty-state of a brand-new
  notebook only.

### 9.3 Output

- `Out [n]` badge in the same gutter.
- Result card (`SoftCard`) with the headline math.
- Steps collapse; the collapsed row shows the count (“4 steps”).
- Next-action chips under the result.
- Error card: warning colour, translated code if available, kernel message,
  and “Try a nearby example: …” with the example as a tappable chip that
  replaces the source and runs.
- Definition output: one line, `a = 3` or `f(x) = x^2 + a`, plus the cell
  number that last defined it.
- Stale overlay: a small banner on the output, not a modal, with “Run” and
  “Why?” (explains the environment version).
- No result is rendered for a running cell; a 2 dp progress bar is enough.

### 9.4 Accessibility and i18n

- Every icon button has a tooltip and a semantics label.
- The prompt badge is not the only indicator of state; a text label is
  available to screen readers.
- Math stays LTR inside an RTL page; prose follows the app direction.
- New keys go into all six catalogues (`en`, `fa`, `de`, `es`, `fr`, `ru`).
  Proposed keys:
  - `ui.notebook_session`
  - `ui.notebook_restart`
  - `ui.notebook_restart_confirm`
  - `ui.notebook_stale`
  - `ui.notebook_stale_why`
  - `ui.notebook_run_stale`
  - `ui.notebook_source_changed`
  - `ui.notebook_definitions_removed`
  - `ui.notebook_undo`
  - `ui.notebook_steps`
  - `ui.notebook_step_rule`
  - `ui.notebook_numeric_answer`
  - `ui.notebook_empty_hint`
  - `ui.notebook_session_empty`
  - `ui.notebook_delete_last_cell`
- Existing keys reused: `ui.notebook`, `ui.notebook_add_cell`,
  `ui.notebook_cell_hint`, `ui.notebook_clear_outputs`,
  `ui.notebook_defined`, `ui.notebook_hint`, `ui.notebook_run_all`,
  `ui.editor_evaluate`, `ui.delete`, `ui.examples`, `ui.did_you_mean`,
  `ui.try_a_nearby_example`.

---

## 10. Removal and redirect plan

1. Port preview, ambiguity chips, templates, examples and the nearby-example
   hint into the cell widgets. Do not port `_isKernelCall`, `_looksLikeMatrix`,
   or the limit/derivative/integral regexes: the kernel's `action: "auto"`
   already dispatches those document calls. Two non-call forms still need a
   bridge in `NativeKernelClient`: a bare differential equation, because the
   algebra entry treats `y'` as a symbol and can return a wrong root set, goes
   to the same library's ODE entry; a bare matrix literal, which is not a
   document call, goes to `linalg_det`. Both are projected into `KernelResult`,
   and the ODE path carries `type_id` so the notebook can show the family.
2. Delete `app/lib/src/shared/workbenches/universal_solver_page.dart`.
3. Keep `const int kUniversalSolverPage = 165;` in `page_ids.dart`.
4. In `main.dart`:
   - `if (_index == kUniversalSolverPage) return NotebookPage(...)` with the
     seed expression passed as the first cell's source;
   - `_titleFor` returns `ui.notebook` for both 165 and 263;
   - `_pageKeyFor` / start-page persistence keeps 165 valid but resolves to
     the notebook.
5. In `home.dart`, map both IDs to the notebook card and label the quick
   “type an expression” action to open the notebook with a seeded cell.
6. In `navigation.dart`, remove the separate “Solve anything” destination;
   keep “Notebook”. A persisted selection of 165 still selects the notebook.
7. In `settings_page.dart`, remove the 165 entry from the start-page list (or
   keep it as a redirect-only alias; the list should not offer two names for
   one page). Persisted 165 values are migrated when read.
8. Update tests that expect a “Solve anything” page or tooltip; they must now
   expect a notebook cell seeded with the expression and the same solve
   behaviour.
9. Update `README.md`, `docs/architecture.md`, `docs/refactoring-plan.md`
   and the scanner route notes that mention the universal solver.

No page IDs are renumbered. No persisted route becomes invalid.

---

## 11. Phases

### Phase 1 — notebook core (this work)

- `KernelResult`, `KernelStep`, `KernelClient`, `NativeKernelClient`.
- `NotebookDocument`, `NotebookCell`, `NotebookOutput`.
- `NotebookSession`, environment snapshots, execution order, history.
- `NotebookController`: run, run all, restart, clear, add/delete, stale rules.
- Rewrite `notebook_page.dart` around the controller.
- Port the universal-solver cell UX.
- Delete the universal solver and redirect 165.
- i18n keys in all catalogues.
- Tests: document serialization, session semantics, execution order, stale
  marking, definitions, deletion, errors, Run all, kernel result parsing,
  widget behaviour, redirect.
- Update docs and both skill files.
- Verify `flutter analyze` and `flutter test` against the baseline
  (743 passed / 20 skipped; 35 info notices, 0 errors/warnings).

### Phase 2 — workspace features (implemented)

- Markdown cells with an editor/rendered toggle. The renderer covers headings,
  lists, quotes, fenced code, rules and display math, plus inline bold, italic,
  code and `$...$`; it deliberately stops short of CommonMark.
- Save/open with autosave. The store keeps a working document and a named list;
  the export format is `infinit.notebook/1` and the store envelope is
  `infinit.notebook-store/1`. Import rejects an unknown schema or an empty
  cell list instead of guessing.
- Tables and plots from kernel output. A list-of-lists `result_ir` renders as a
  matrix table; single-variable expression results gain an optional plot driven
  by the sampling endpoint, with numeric session variables substituted as
  constants.
- Variable inspector from the session (variable or function, defining cell,
  `Out[n]`), and an execution-history panel that can insert `Out[n]`.
- `Out[n]` references are resolved before kernel evaluation; a missing or empty
  reference becomes a cell error instead of a silent free symbol.
- HTML report export with print styles; the browser's “Print to PDF” produces
  the PDF. MathJax is loaded from a CDN when the reader is online, and the
  LaTeX source stays readable offline. No PDF dependency was added.
- Precise staleness: each executed cell stores the fingerprint of every name it
  read, including names reached through function bodies. Phase 1 documents
  without that map keep the conservative environment-stamp fallback.
- Opt-in auto-run of dependants remains deferred; running the stale cell is
  still the explicit action.

Persistence locations are `$XDG_CONFIG_HOME/infinit/notebooks.json` (Linux),
`%APPDATA%\\infinit\\notebooks.json` (Windows) and the existing
`ir.infinit/settings` key-value channel on Android. Autosave is debounced by
900 ms and flushed on page disposal. The envelope remembers which saved record
the working document belongs to, so a relaunch restores the title and Save
updates that record instead of creating a duplicate. A widget test injects an
in-memory store, so tests never write to the reader's disk.

Verified after Phase 2 with 762 tests passed / 20 skipped and 29 analyzer info
notices (0 errors, 0 warnings).

### Phase 3 — native session (measured; no session object added)

The gate was a measurement, not an assumption:

- A 50-definition session previously added about 0.44 ms to every
  `calc_kernel_eval_json` call (0.23 ms with no env, 0.66 ms with 50
  variables). Almost all of it was `expandSessionEnv` recompiling two
  `std::regex` patterns per variable per expansion step, not Dart bookkeeping
  or env JSON transport.
- `expandSessionEnv` now compiles each variable pattern lazily, only when the
  name occurs in the expression. The same 50-variable bench costs 0.20 ms
  with 3 of 50 names used; the worst case where all 50 names appear is
  dominated by the much larger expression itself.
- A stateful C++ session handle would still need per-call expansion for the
  expression, and would add FFI lifecycle, cancellation and cross-isolate
  state to the Dart boundary. There is no measured benefit left to pay for
  it, so the architecture keeps the stateless `env` contract and does **not**
  add a native session object or C ABI entry point.
- The one kernel path that could not see the Dart session, the ODE workbench
  entry, now shares the same `env` expansion as the kernel through an additive
  field on its existing request JSON. No C ABI entry was added or changed.

Verified after Phase 3 with 764 Flutter tests passed / 20 skipped, 276 native
tests passed, and 29 analyzer info notices (0 errors, 0 warnings).

---

## 12. Testing strategy

### 12.1 Unit

- `NotebookDocument` JSON round-trip preserves IDs, sources, outputs,
  execution counts and metadata; unknown fields survive.
- Cell IDs are unique and never reused after deletion.
- `KernelResult.fromJson` preserves every field, including `solution_set`,
  `next_actions`, `action`, `kind`, `numeric_only`, and `steps[].rule_id`.
- A malformed kernel response throws `KernelProtocolException`.
- `NotebookSession`:
  - definitions commit in execution order, not document order;
  - redefining a name replaces the old value and bumps the version;
  - deleting a definition removes it and bumps the version;
  - an environment snapshot is immutable while a request is in flight;
  - Run all resets counters and environment.
- `NotebookController` with `FakeKernelClient`:
  - a cell that runs out of order sees only committed definitions;
  - editing a definition marks dependants stale, and an unrelated definition
    does not;
  - a function call depends on the names its body reads;
  - a failed cell does not commit;
  - a late response from a cancelled request is discarded;
  - Run all executes in document order and assigns `In[1..n]`;
  - delete definition → dependants stale → undo restores the exact
    fingerprint, so the answer becomes current again;
  - `Out[n]` resolves against execution history and a missing `Out[n]` is a
    cell error without a kernel call;
  - markdown cells never execute or contribute definitions.
- `NotebookStore` over an in-memory storage: save/reload, autosave,
  delete, export/import round-trip, invalid schema rejection.
- `notebookToHtml` escapes source text and preserves display math.
- Native C ABI and `NativeKernelClient`: an ODE cell receives the session
  `env`, so a defined variable and a parameterised function are substituted;
  a malformed envelope returns `bad_environment`.

### 12.2 Widget

- A new notebook is empty and adds a cell.
- Typing a derivative and running shows `Out [1]` and math.
- A definition cell shows a definition output and the session strip.
- A later cell can use the definition.
- An error shows the diagnostic and a nearby example.
- Stale badge appears after editing the definition cell.
- Run all produces `In[1..n]` in document order.
- Ambiguity chip replaces the source.
- Template inserts the call and places the caret.
- Redirect: opening page 165 with a seed shows the notebook with that source.

### 12.3 Contract and audit

- The C ABI is unchanged: diff `core/calc_kernel/include/calc_kernel/c_api.h`
  and `core/calc_kernel/src/kernel/c_api.cpp` must be empty.
- `scripts/audit/check_i18n.sh` passes with the new keys in all catalogues.
- `check_sources`, `check_routes`, `check_docs` pass.
- `python/audit/check_docs.py` still validates the documented kernel JSON
  examples (the architecture document must not add a fake request block that
  the checker executes; use fenced `json` only for real contract examples).
- Analyzer output is compared before/after; no new warnings.
- Test count is compared before/after; no test is deleted without a
  replacement.

### 12.4 Performance

- Preview is debounced and never runs for an empty cell.
- A notebook with 50 cells must not parse all cells on every keystroke; only
  the edited cell previews.
- Run all is sequential and reports progress; the UI stays responsive because
  kernel calls run in an isolate.

---

## 13. Risks and mitigations

| Risk | Mitigation |
|---|---|
| Conservative stale marking over-invalidates | Document it; Phase 2 static references; the badge explains “environment changed”, not “this cell used that name” |
| Environment expansion grows with many definitions | Cap the committed environment (for example 64 entries) and show a clear error; exactness is preserved by refusing, not truncating silently |
| Duplicate names across cells | Last committed wins; the session strip shows the winner; a warning on the losing cell |
| Self-referential definitions | Client-side free-name check; kernel error if it slips through |
| Out-of-order execution confusion | `In[n]` reflects execution order; the session strip is the visible state; Run all is one click |
| Kernel result fields drift | `KernelResult` is parsed from the documented contract; a contract test uses a canned full response |
| Deleting a definition surprises Jupyter users | Undo snackbar and an explicit note that deletion changes the session |
| Two free-form surfaces during migration | Delete the universal solver in the same phase; no long-lived duplicate |
| i18n drift | Keys added to all six catalogues; the audit script is the gate |
| Page-ID regression | 165 stays defined and is covered by a redirect test |

---

## 14. Acceptance criteria

Phase 1 is complete when:

1. `NotebookPage` has no `SolveResult` field and no document-order
   environment scan.
2. A cell's environment comes from committed execution order.
3. `KernelResult` preserves `solution_set`, `next_actions`, `action`, `kind`,
   `numeric_only` and `steps[].rule_id`.
4. Editing a definition marks dependants stale; deleting it removes the
   definition and marks dependants stale; Undo restores both.
5. Run all is a fresh session in document order.
6. The universal solver file is gone, page 165 redirects to a seeded
   notebook, and no navigation entry points at a missing page.
7. All new keys exist in `en`, `fa`, `de`, `es`, `fr` and `ru`.
8. `flutter analyze` has no new diagnostics and `flutter test` has no
   regressions against the recorded baseline.
9. `README.md`, `docs/architecture.md`, `docs/refactoring-plan.md`, the i18n
   notes and both skill files describe the new surface.
10. No packaging or release build was run.

---

## 15. References

1. Jupyter messaging protocol, version 5.5 —
   <https://jupyter-client.readthedocs.io/en/latest/messaging.html>
2. nbformat v4 format description —
   <https://nbformat.readthedocs.io/en/latest/format_description.html>
3. Pluto.jl, “Reactivity in Pluto.jl” —
   <https://plutojl.org/en/docs/reactivity/>
4. marimo, “Running cells” (reactivity) —
   <https://docs.marimo.io/guides/reactivity/>
5. A. Rule et al., “Ten Simple Rules for Reproducible Research in Jupyter
   Notebooks”, arXiv:1810.08055 —
   <https://arxiv.org/abs/1810.08055>

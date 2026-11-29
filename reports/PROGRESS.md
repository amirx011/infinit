# Bug-hunt progress

Resume by reading this file, `reports/DECISIONS.md` and `git log`.

## Phase 0 — harness

- `python/bughunt/harness.py`: calls the core through the JSON C ABI, per-case
  timeout, pass/fail/timeout outcomes.
- `python/bughunt/ode_corpus.py` + `classify_ode.py`: 406 labeled equations and
  the confusion matrix (`reports/ode_classification.md`).
- Existing corpora reused: `testdata/corpus.json`, `python/tests/compare_cpp.py`.

## Phase 1 — differential equations

Done: six bugs fixed (reports/ode_bugs.md), policy documented
(docs/ode_method_selection.md), regression tests (core/test/test_ode_policy.cpp),
classification 406/406.

Next: method-selection coverage for order >= 3 variation of parameters,
initial-value problems through the topic API, step-text replay.

## Later phases

Not started yet: linear algebra property tests (phase 2), calculus and the other
modules (phase 3), cross-cutting robustness (phase 4).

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

## Phase 2 — linear algebra

Done. `python/bughunt/linalg_hunt.py` covers 31 features with 1 000 random
cases each (1x1–6x6, entries in `[-6, 6]`) plus 25 edge cases, against SymPy
and NumPy oracles. Final run: **31 000/31 000 cases and 25/25 edge cases pass**
(seed 20261129, 212 s, `reports/linear_algebra_hunt.json`).

Eighteen engine bugs were found and fixed (reports/linear_algebra_bugs.md),
with regression tests in `core/test/test_linear.cpp::testPhase2Regressions()`:
the 4x4 size cap, whitespace-separated rows, FFT length, wide QR, the
`integer_overflow` mapping, divergent iterative solvers, the power-iteration
certificate and dominance check, irrational/complex diagonalisation, decimal
coefficients read as zero, the matrix-exponential sign, numeric certificates
compared exactly, the rational-product overflow, the `Pow`-distribution
overflow, characteristic-polynomial factorisation overflow, decimal
`P D^k P^{-1}`, and the 18-digit entry limit.

The engine now accepts 1x1–6x6 everywhere, reduces whole rational products in
128 bits, and falls back to a verified numeric diagonalisation only where the
exact form is unreachable.

## Phase 3 — calculus and the remaining modules

Done. Two harnesses:

* `python/bughunt/calculus_hunt.py` — 17 calculus workbenches, 1 000 random
  cases each, SymPy/mpmath oracles. Final run: **16 999/17 000 pass, 0
  failures, 193 s** (`reports/calculus_hunt.json`). The one non-pass is a
  documented int64 range limit (`integer_overflow`), counted as
  `range_limited`.
* `python/bughunt/topic_hunt.py` — 67 topic workbenches, 200 random cases each.
  Final run: **13 400/13 400 pass, 0 failures, 967 s**
  (`reports/topic_hunt.json`). With the 31 linear-algebra features of phase 2
  this covers all 99 names the dispatcher in `core/src/topics.cpp` accepts;
  `damped_oscillation` is the `spring_mass` alias and is covered there.

Nineteen bugs were found and fixed (`reports/calculus_bugs.md`), with
regression tests in `core/test/test_topic_regressions.cpp`,
`core/test/test_calculus_more.cpp` and `core/test/test_regression.cpp`: the
`integer_overflow` mapping on the calculus path, cosmetic normalisation that
could fail a correct answer, the envelope of a reciprocal-parameter family, the
Bertrand series test, the system matrix text, partial-cell parsing, numeric
parameters sent as text, a `y`-dependent PDE profile, irrational 2x2
fundamental matrices, the round-off order check, the small-N Fourier
convergence tolerances, the non-hyperbolic equilibrium check, the Frobenius
smaller root, its truncated presentation and its hardcoded checks (including
the log-free resonance of the half-order Bessel equation), the doubled inverse-Laplace numerator,
three checks that passed without a probe, the eigenfunction sign in the BVP
table, the rationalised `sqrt(A/C)` in `pde_separation`, and the Taylor
workbench returning the antiderivative when no expansion exists.

The classical scanner is excluded on purpose: the plan replaces it with the
recognizer of `MATH_RECOGNITION_PLAN_V2.md` and says not to spend time on the
old path. Its corpus is `python/bughunt/` + `mathrecog_research/reports/`
(`domain_slice.json`, `boost_eval`), recorded with the recognition work.

Every legitimate refusal is now an explicit error code with a message
(`bad_profile`, `singular`, `integer_overflow`, `irrational_eigenvalues`, …) and
a refused topic reports no checks, so a verified result always has all checks
passing.

Next: phase 4 (cross-cutting robustness), then the UI/UX plan and the remaining
anomaly audit phases.

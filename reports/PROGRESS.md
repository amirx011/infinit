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

## Phase 4 — cross-cutting robustness

The corpora of phases 1–3 answer "is the mathematics right". Phase 4 asks
whether malformed, oversized or adversarial input can crash, hang, or answer
differently on a second run or in another language. Two new harnesses:

* `python/bughunt/fuzz_api.py` — forks a child per case and classifies the exit
  status, so a crash or a hang is observed instead of taking the run down.
  Three families: raw JSON bytes (empty, malformed, huge numbers, deeply nested,
  odd Unicode, corrupted bytes), mutated expressions through the calculus
  modes, and random parameters for every topic name.
* `python/bughunt/robustness.py` — `determinism` (the same request twice),
  `parity` (English against Persian, comparing everything that is not text) and
  `timeouts` (adversarial parameter combinations under a deadline).

Measured on the release build: **2 500/2 500** JSON cases, **2 500/2 500**
expression cases and **2 436/2 436** topic cases with no crash and no hang;
**127** determinism cases with **0** mismatches; **127** parity cases with **0**
math and **0** text differences; **25** adversarial timing cases with **0**
problems (one informational slow case, `chaos_attractor` at 200 000 steps in
3.65 s).

An ASan+UBSan build (`core/build-asan`, clang; gcc's sanitizer runtime is broken
on this machine) runs the whole `ctest` suite (**269/269**, no sanitizer report)
and the fuzz families (**400/400**, **400/400**, **348/348**). The corpora are
sampled there (100 linear-algebra, 50 calculus and 20 topic cases per feature)
because instrumentation multiplies every allocation; the full corpora stay on
the release build.

Fourteen defects were found and fixed, each with a regression test (ROB-014 is
a documented cost, not a defect): a LaTeX
nesting stack overflow, an infinite recursion in the ODE dependent-variable
detection (`y'' = c`), `double`→`long long` conversion past 2^63, `llround` on
out-of-range values, invalid UTF-8 echoed into the response, a stale error code
after a successful numeric fallback, `INT64_MIN` negation and magnitude, a
swallowed `EngineError` code, a periodic-wrap loop that never terminates at
`x = 1e308`, a matrix parsed in full before being refused, integer parameters
cast from out-of-range doubles, a square-root simplification that overflowed,
a Taylor refusal that replaced the real reason, an explanation lost on a
singular point, and an unbounded derivative of a nested quotient.
`reports/robustness.md` has the write-ups and the measured numbers.

Next: phase 5, the triage of every defect by root cause (`reports/bugs/`), the
before/after pass-rate table (`reports/pass_rates.md`), then the UI/UX plan.

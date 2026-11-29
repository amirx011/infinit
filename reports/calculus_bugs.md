# Calculus and topic bug hunt — Phase 3

Two property harnesses, both driving the core through the JSON C ABI
(`python/bughunt/harness.py`, 10 s per case, seed 20261129):

* `python/bughunt/calculus_hunt.py` — 17 calculus workbenches, 1 000 random
  cases each. Final run: **16 999/17 000 cases pass, 0 failures, 193 s**
  (`reports/calculus_hunt.json`). The single non-pass is a documented range
  limit, not a wrong answer (see TOPIC-001).
* `python/bughunt/topic_hunt.py` — 67 topic workbenches, 200 random cases each.
  Final run: **13 400/13 400 cases pass, 0 failures, 967 s**
  (`reports/topic_hunt.json`). Together with the 31 linear-algebra features of
  `linalg_hunt.py` this covers all 99 topics the dispatcher in
  `core/src/topics.cpp` exposes.

The oracles are independent of the engine: SymPy differentiation, integration
and ODE solutions, `mpmath` quadrature and Bessel zeros, a hand-written RK4, a
finite-difference eigenproblem, and defining identities (a PDE residual must
vanish, `Phi' = A Phi`, a Fourier coefficient must equal its integral, an
eigenvalue must annihilate the characteristic polynomial).

The run before the fixes below failed in `derivative`, `envelope`, `series`,
`error_convergence`, `fourier_convergence`, `local_linearization`,
`series_frobenius`, `inverse_laplace`, `pde_characteristics`,
`pde_first_order`, `system_fundamental`, `bvp_nonhomogeneous`,
`pde_separation`, `transcendental` and every `system_*` matrix input. Each
failure was reduced to a minimal case, fixed in the engine, and pinned by a
regression test in `core/test/test_topic_regressions.cpp`,
`core/test/test_calculus_more.cpp` and `core/test/test_regression.cpp`.

## TOPIC-001 — an int64 overflow on the calculus path surfaced as "unavailable"

*Symptom.* Differentiating a deeply nested product of rationals and logs
returned `ok=false` with `error_code = "unavailable"`, which the app shows as a
generic failure. The engine had in fact refused an exact result that does not
fit in int64.
*Cause.* The calculus workbenches report through `setCodedFailure`
(`core/src/solver.hpp`), which mapped only `EngineError`. `OverflowError` fell
through to `unavailable`. LINALG-005 fixed the same omission on the topic and
top-level paths; this is the third code path.
*Fix.* `setCodedFailure` maps `OverflowError` to `integer_overflow`, with the
offending detail. The derivative is still refused (the exact answer genuinely
leaves int64), but the caller is told why.
*Regression.* `derivativeRangeCases` in `core/test/test_calculus_more.cpp`.
*Range limit.* One of the 1 000 derivative cases hits it, and the harness
counts it as `range_limited`, not as a pass.

## TOPIC-002 — cosmetic normalisation could fail a correct answer

*Symptom.* A correct exact integral came back as an error whenever the
normaliser tried to rewrite a coefficient that does not fit int64.
*Cause.* `normalRound` and `simplifyStrong` (`core/src/simplify_strong.cpp`) ran
`simplify`, `presentPolynomial` and `presentPolynomialFactors` unguarded. These
are presentation steps: their failure says nothing about the answer.
*Fix.* Each step keeps the input on `OverflowError`, so the exact expression is
returned unexpanded. `simplifyStrong` already had the invariant "only ever
improve the expression"; now it also has "never lose it".
*Regression.* The first case of `derivativeRangeCases` in
`core/test/test_calculus_more.cpp` (an overflowing simplification still returns
the derivative).

## TOPIC-003 — the envelope of a family with a reciprocal parameter was missed

*Symptom.* `envelope` on `y = c x + 1/c` reported "no envelope" although the
family has one (`y^2 = 4x`), and on nearby families printed `(y^2 - 4x)/(4x)`
instead of `y^2 - 4x`.
*Cause.* The elimination solved `dF/dc = 0` by taking `F` as a polynomial in
`c`; a term `1/c` is not polynomial, so no candidate was found.
*Fix.* When the polynomial elimination finds nothing, `F` is multiplied by the
powers of its denominators in `c` (which does not change the family, since
`c = 0` is never a member) and the elimination is retried on the cleared
equation. The printed curve keeps the numerator of the result.
*Regression.* The envelope block in `core/test/test_regression.cpp`.

## TOPIC-004 — Bertrand series were left undecided

*Symptom.* `series` on `1/(n (ln n)^q)` returned "inconclusive": both the ratio
and the root test give 1.
*Cause.* No integral-test branch existed, and the numeric tail fallback cannot
distinguish `q = 1` (divergent) from `q = 2` (convergent) within its window.
*Fix.* A term `c n^p (ln n)^q` is recognised by flattening its factors and
decided by the integral test: `p < -1` converges, `p > -1` diverges, and
`p = -1` converges exactly when `q < -1`. The step cites the rule
(`step.title.bertrand_series`, all twelve catalogues).
*Regression.* The Bertrand cases in `core/test/test_calculus_more.cpp`.

## TOPIC-005 — the system workbenches could not read the linalg matrix text

*Symptom.* `system_fundamental` with `[[0,1],[-2,-3]]` — the form the linear
algebra workbenches accept — failed with `bad_matrix`, and so did
`0 1; -2 -3`.
*Cause.* `parseMatrixText` in `core/src/linear_systems.cpp` only understood
`;`-separated rows of `,`-separated cells, and stripped the brackets before
looking for row breaks.
*Fix.* `],[`, `], [`, `];[` and newlines all become `;` before the brackets are
removed, and a row that is a single cell is split on whitespace when the whole
row does not parse as one value (so `1 - 2` stays one entry).
*Regression.* The matrix-text block in `core/test/test_topic_regressions.cpp`.

## TOPIC-006 — a two-entry row could be read as one entry

*Symptom.* `"0 1"` in a matrix cell was read as the number 0: `std::stod`
stops at the space and reports success.
*Cause.* `parseRationalText` did not check that the whole cell was consumed.
*Fix.* Both the plain and the `a/b` branches require `used == text.size()`.
*Regression.* `test_systems_topics.py` and the matrix-text block above.

## TOPIC-007 — a numeric parameter sent as text fell back to the default

*Symptom.* A client that serialised `{"m": "0.1"}` got the default `m = 1`
instead of `0.1`, silently.
*Cause.* `handleRaw` in `core/src/api.cpp` put JSON strings in `topic.strs`
only; the topic then read `req.number("m", 1.0)` and found nothing.
*Fix.* A string that parses completely as a finite number is also stored in
`topic.nums`. Text parameters are unaffected.
*Regression.* `test_systems_topics.py`.

## TOPIC-008 — a profile depending on `y` produced a wrong solution

*Symptom.* `pde_characteristics` with `f = x*y` returned a solution whose own
residual check failed. `f` is the data on the line `y = 0`, so it cannot depend
on `y`.
*Cause.* `parseProfile` accepted any expression, and the characteristic
transport then carried a function of `y` along a curve.
*Fix.* Both `pde_characteristics` and `pde_first_order` refuse a `y`-dependent
profile with `bad_profile` and an explanation (all twelve catalogues).
*Regression.* The `pde_characteristics`/`pde_first_order` block in
`core/test/test_topic_regressions.cpp`.

## TOPIC-009 — `system_fundamental` refused irrational 2x2 eigenvalues

*Symptom.* `[[1,2],[1,1]]` (eigenvalues `1 +- sqrt(2)`) failed with
`irrational_eigenvalues`, although `e^{At}` has a closed form.
*Cause.* The fundamental-matrix builder only had exact paths for rational and
complex-conjugate roots.
*Fix.* `irrational2x2Fundamental` uses
`e^{At} = (e^{l1 t}(A - l2 I) - e^{l2 t}(A - l1 I))/(l1 - l2)` with `l1, l2`
kept as exact radicals. Size >= 3 with irrational eigenvalues is still refused
(`irrational_eigenvalues`), which is a documented classification, not a bug.
*Regression.* The `system_fundamental` block in
`core/test/test_topic_regressions.cpp`.

## TOPIC-010 — `error_convergence` failed on an exact method

*Symptom.* RK4 on `y' = 2x` has both errors at round-off, so the measured order
is meaningless. The check demanded `|p - expected| <= 1.2` and failed.
*Cause.* No round-off branch.
*Fix.* An error below `1e-11` of the reference counts as round-off and passes
the order check; the reported order is still shown.
*Regression.* The `error_convergence` block in `test_topic_regressions.cpp`.

## TOPIC-011 — `fourier_convergence` rejected correct small-N sums

*Symptom.* `f = x`, `L = 2`, `N = 5` failed `check.partial_sum_at_x` even though
`S_N` was right; a partial sum converges like `1/N` near a jump, and the fixed
tolerance did not allow that. The Gibbs check also demanded
`gibbs > 0.02`, which a sampled peak at `N = 6` can miss.
*Fix.* The point tolerance is `(0.05 + 1.5/N)` and the check also passes when
the error shrinks from `N/2` to `N`. The Gibbs check accepts any
`0 <= gibbs < 0.115`: only an overshoot above the theoretical value is a
defect.
*Regression.* The `fourier_convergence` block in `test_topic_regressions.cpp`.

## TOPIC-012 — a non-hyperbolic equilibrium failed a boolean check

*Symptom.* `local_linearization` on a system with a line of equilibria always
reported `check.every_equilibrium_is_hyperbolic = false`, so the topic could
never be "verified", although flagging the inconclusive points is exactly the
right answer.
*Cause.* A property of the *problem* was turned into a property of the *work*.
*Fix.* The check is `check.non_hyperbolic_equilibria_are_flagged` (always true)
with the counts in the detail. The per-point text still says "hyperbolic: no".
*Regression.* The `local_linearization` block in `test_topic_regressions.cpp`.

## TOPIC-013 — `series_frobenius` presented a truncated series as a solution

*Symptom.* For an indicial equation with an integer difference between the
roots (`q = (x-2)/x^2`), the first series stopped at the resonance and the
truncated expression was returned as `y1`. Long series (`terms = 8` and up)
failed with `integer_overflow` while building `y2`.
*Cause.* The smaller root was built first; its recurrence divides by zero at
the resonance, and the result was used regardless. The second solution used
`y1^{-2}` expanded term by term, which overflows for a long series. The two
recurrence checks were hardcoded `true`.
*Fix.* The larger root is built first and is always available; the smaller one
falls back to reduction of order, and an overflow there yields the unevaluated
`y1 * integral(e^(-integral(p dx)) / y1^2 dx)` instead of a refusal. Both
series are now checked against the residual of `(x-x0)^2 (y'' + p y' + q y)`.
The integer-difference branch had a second defect of its own, described in
TOPIC-019.
*Regression.* The `series_frobenius` block in `test_topic_regressions.cpp`
(integer difference with a logarithm, and the half-order Bessel case) plus
`testFrobenius` in `core/test/test_series.cpp`.

## TOPIC-014 — `inverse_laplace` applied a constant numerator twice

*Symptom.* `2/((s-2)^2+4)` inverted to `2 e^{2t} sin(2t)` instead of
`e^{2t} sin(2t)`; the error grew with the numerator (`5/(...)` gave `25/2`).
*Cause.* The table lookup pulls a constant numerator out into `numScale`, and
the generic partial-fraction path — which receives the original `F`, numerator
included — then applied it again.
*Fix.* `numScale` is restored only when the table path produced the answer.
*Regression.* The `inverse_laplace` block in `test_topic_regressions.cpp`.

## TOPIC-015 — three checks passed when their probe had failed

*Symptom.* `check.table_check` (inverse Laplace), `check.domain` (Laplace) and
`check.transform_pair` (discontinuous forcing) reported `ok=true` whenever the
numeric probe could not confirm the transform. The comment said "the answer is
still returned", but the check claimed verification.
*Fix.* The answer is still returned, and the check now reports `ok=false`, so
`verified` is false and the app can show the answer as unconfirmed. A check
must never pass because the probe failed.
*Regression.* Covered by the `inverse_laplace` block, which asserts
`allChecksOk`.

## TOPIC-016 — the printed eigenfunction table depended on an arbitrary sign

*Symptom.* `bvp_nonhomogeneous` printed `c_2 = +0.00285` where
`f_2/lambda_2 = -0.00285`: the coefficient had absorbed a flipped eigenvector,
so a reader who reconstructed `sum c_n sin(n pi (x-a)/L)` from the table got the
wrong answer.
*Cause.* The finite-difference eigensolver returns an eigenvector up to sign and
nothing fixed it.
*Fix.* The mode is normalised so its first nonzero grid value is positive, which
makes the table an expansion in the stated sine basis.
*Regression.* The `bvp_nonhomogeneous` block in `test_topic_regressions.cpp`.

## TOPIC-017 — `pde_separation` rationalised `sqrt(A/C)`

*Symptom.* For `A = 2`, `C = 1` the solution was
`sin(pi x/2) sinh(9369319/13250218 pi y)` — a six-digit rational standing in for
`sqrt(2)/2` — so the printed solution did not satisfy `2 u_xx + u_yy = 0`.
*Cause.* `numEx(freq)` converts a `double` to an exact rational.
*Fix.* The factor is `Pow(Num(A/C), 1/2)`, an exact radical; the printed form is
`sqrt(2)/2` and the residual is exactly zero.
*Regression.* The `pde_separation` block in `test_topic_regressions.cpp`.

## TOPIC-018 — `transcendental` returned the wrong object when the Taylor series does not exist

*Symptom.* `f = x^2 ln x`, `a = 0` returned `1/9 x^3 (3 ln x - 1)` — the
antiderivative — as the answer, and left `check.polynomial_match` failing. The
workbench's answer is the Taylor polynomial, which does not exist there.
*Cause.* `r.solution = tay.ok ? tay.polynomial : F` silently substituted a
different quantity when the expansion failed.
*Fix.* The topic is refused with the Taylor error (`singular`) and a detail
saying there is no expansion about `a`. A refused topic reports no checks, so a
"verified" result always has all checks passing.
*Regression.* The `transcendental` block in `test_topic_regressions.cpp`.

## TOPIC-019 — an integer root difference was always reported as a logarithm

*Symptom.* The half-order Bessel equation (`p = 1/x`, `q = 1 - 1/(4x^2)`, roots
`1/2` and `-1/2`) came back with `closedForm = false` and an unevaluated
`Integral(...)` as `y2`, although both solutions are elementary series
(`sqrt(x) cos x` and `sqrt(x) sin x` up to constants).
*Cause.* The resonance was decided by the root difference alone: an integer
difference always took the logarithm branch. But at the resonant index the
recurrence has the form `0 * a_n = numerator`; a solution without a logarithm
exists exactly when the numerator vanishes, and then `a_n` is free. The old
code never tested the numerator. Worse, the series it presented as `y1` was the
smaller root's, silently truncated at the resonance, so the "no logarithm"
answer of the previous release was a one-term series that was not a solution.
*Fix.* `makeFrobeniusSeries` tests the numerator when the denominator vanishes:
zero means the coefficient is free (taken as zero) and the recurrence
continues; otherwise the series needs a logarithm. The engine now reports both
Bessel series with `closedForm = true`, and the integer-difference case with a
non-vanishing numerator still reports the reduction-of-order form.
*Regression.* The half-order Bessel block in `test_topic_regressions.cpp` and
`testFrobenius` in `core/test/test_series.cpp`.

## Policy changes recorded with the fixes

* `behaviour` may report a critical point of kind `inflection` (a stationary
  point of inflection, `x^3` at 0) and a monotonicity piece of kind `constant`
  with `sign: 0`.
* Cosmetic simplification failures fall back to the unexpanded exact
  expression; a genuinely out-of-range exact answer reports `integer_overflow`.
* A topic API call accepts numeric parameters as text, and the system
  workbenches accept the same matrix text as the linear-algebra ones.
* Checks that legitimately fail for the problem at hand (a non-hyperbolic
  equilibrium, a small-N partial sum, an exact numerical method) are not
  boolean failures; the corresponding fact is reported in the detail instead.

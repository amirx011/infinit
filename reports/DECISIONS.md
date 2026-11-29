
## D-014 — `method` is additive, `type_id` stays
The UI needs the method name, but the classification (`linear_cc`,
`reduction_missing_y`) is already consumed by tests and the app. `method` is a
new additive field with a stable vocabulary (docs/ode_method_selection.md);
`type_id` keeps its meaning.

## D-015 — Non-elementary integrals are kept, not approximated
Variation of parameters now returns the exact `Integral(...)` node with
`closed_form=false` instead of refusing the equation. The candidate is verified
through the algebraic `u_i'` system, which is equivalent by the theorem, so an
unverified answer is still never shown.

## D-016 — Ambiguous classifications accept both methods
Some equations are correctly solved by two documented methods (a Bernoulli
equation that is also separable, `x y' + y = x^3` that is also exact). The
corpus accepts both and the reader keeps its documented order; this is recorded
in `reports/ode_classification.md`, not hidden.

## D-017 — Reduce a whole rational product once, in 128 bits
Multiplying numeric factors pairwise can overflow on an intermediate that the
complete product cancels: `(a/C)^2 * M` is `a^2/C^2` on the way to `a^2/C`.
`Mul` now multiplies every numeric factor (including a power that collapses to
a number) in one 128-bit accumulator and reduces at the end. This keeps the
exact Gram–Schmidt and Cholesky results for ordinary 6x6 integer matrices
without widening `Rational` itself, so the 32-bit ARM build keeps its checked
64-bit path.

## D-018 — Power iteration certifies dominance or refuses
A converged eigenpair is not enough: the topic promises the *dominant* one.
The spectral radius comes from the characteristic polynomial (Durand–Kerner),
and a pair whose magnitude is smaller is refused with
`linalg_power_iteration_not_converged`. A start vector orthogonal to the
dominant eigenvector converges to the next eigenvalue, so every attempt is kept
and the largest magnitude wins.

## D-019 — Entries are int64, the arithmetic decides overflow
The lexer accepts up to 19 digits (the longest in-range int64) and `stoll`
rejects the rest. A 19-digit entry is legal input; whether the *result* fits is
a property of the computation, reported as `integer_overflow`. This is what the
near-2^63 tests in BUG_HUNT_AND_FIX_PLAN.md §5 need.

## D-020 — Numeric certificates are compared in the field they live in
A numeric diagonalisation stores decimal `P` and `P^{-1}` and complex
eigenvalues. Its certificates (`A P = P D`, `P D^k P^{-1} = A^k`) are checked
in complex arithmetic with a tolerance, and the displayed product is built from
the complex factors. Exact work keeps `matricesEqual`; the two paths never
pretend to be the same check.

## D-021 — A refused topic reports no checks
A topic result with `ok = false` carries an error code, a detail and an empty
`checks` array. A "verified" result therefore always has every check passing.
This replaces the old behaviour where a topic could be refused (or could
present a different quantity) and still list a failing check, which the app
could not distinguish from a wrong answer.

## D-022 — A topic answers the question it names, or refuses
`transcendental` reports the Taylor polynomial. When `f` has no expansion about
`a` (x^2 ln x about 0) it refuses with the Taylor error instead of substituting
the antiderivative into `solution`. The same rule retired
`check.every_equilibrium_is_hyperbolic` in `local_linearization`: a property of
the problem is reported in the detail, never as a failing check.

## D-023 — Printed eigenfunction expansions use a canonical sign
A finite-difference eigensolver returns each eigenvector up to sign, which made
the printed coefficient table of `bvp_nonhomogeneous` reconstruct to the wrong
series. The mode is now normalised so its first nonzero grid value is positive,
so `sum c_n sin(n pi (x-a)/L)` is the printed answer. Eigenvalues from that
solve are approximations of order `(n pi h)^2`; the corpus tolerance grows with
`n`, and the solution itself is compared against the exact BVP solution.

## D-024 — Irrational constants in a printed solution stay exact
`pde_separation` printed `sqrt(A/C)` as a six-digit rational, so the displayed
solution did not satisfy its own PDE. Any irrational factor that the engine can
keep symbolic is kept symbolic (`sqrt(2)/2`, `1 +- sqrt(2)`); a decimal is only
printed where the value is genuinely numeric (a finite-difference result, a
quadrature).

## D-025 — A check may not pass because its probe failed
`check.table_check`, `check.domain` and `check.transform_pair` reported
`ok = true` when the numeric probe could not confirm the transform. The answer
is still returned, but the check now reports `ok = false` and `verified` is
false, which is what the app shows as "unconfirmed".

## D-026 — A resonance is not automatically a logarithm
At a regular singular point whose indicial roots differ by an integer, the
smaller root's recurrence has a zero denominator at the resonant index. A
logarithm is required only when the numerator there does not vanish; when it
does, the coefficient is free, zero is a valid choice, and a second log-free
series exists (the half-order Bessel equation). The engine tests the numerator
first and reports both series with `closedForm = true` when it vanishes.

## D-027 — A Frobenius answer is presented from its lowest power
`series_frobenius` computes the larger root's series first, because that
recurrence can never fail, but presents the smaller root's series as `y1`
whenever it exists. The printed answer therefore starts at the lowest power,
which is what `test_regression.cpp` has always required; the larger-root series
is `y2`, and the reduction-of-order form replaces it when a logarithm is
needed.

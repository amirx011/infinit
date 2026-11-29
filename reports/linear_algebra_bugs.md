# Linear algebra bug hunt — Phase 2

Property harness: `python/bughunt/linalg_hunt.py` (JSON C ABI through
`python/bughunt/harness.py`, 10 s per case, seed 20261129).

Final run: **31 features × 1 000 random cases = 31 000 cases, 0 failures**,
plus **25/25 edge cases**, 212 s wall clock on the reference laptop
(`reports/linear_algebra_hunt.json`). Matrices range over 1x1–6x6 with entries
in `[-6, 6]`; vectors and bases cover 1–6 dimensions.

The oracle is independent of the engine: SymPy for the exact properties and
NumPy (`eigvalsh`, `svd`, `solve`, a scaling-and-squaring exponential) for the
numeric ones.

The run before the fixes below reported failures in `gram_schmidt`,
`positive_definite`, `power`, `norm`, `power_iteration`, `iterative`,
`projection` and the overflow edge cases. Every failure was reduced to a
minimal case, fixed in the engine, and pinned by a regression test in
`core/test/test_linear.cpp::testPhase2Regressions()`.

## LINALG-001 — a 6x6 matrix was rejected as "too large"

*Symptom.* Every exact workbench stopped at 4x4 (`parseMatrixText(..., 4)`), so
a legal 6x6 matrix failed with `linalg_matrix_too_large` even though the
arithmetic is exact.
*Cause.* The size cap was a UI decision from the first release.
*Fix.* Cap raised to 6 for all exact workbenches (determinant, inverse, LU,
rank, solve, diagonalisation, powers, SVD, …); the numeric workbenches already
accepted 6.
*Regression.* `linalg_det`/`linalg_rank`/`linalg_inverse`/`linalg_lu` on a 6x6
matrix.

## LINALG-002 — whitespace-separated rows were folded into one number

*Symptom.* `"1 2; 3 4"` was read as a 2x1 matrix (or a product) instead of
`[[1, 2], [3, 4]]`; the same text copied from a textbook gave a wrong
determinant.
*Cause.* Rows were split on `,` and `;` only, so a space-separated row stayed a
single cell and was parsed as one expression.
*Fix.* A token probe decides per row: if splitting on whitespace yields only
number tokens whose count matches the other rows, the row is split into
entries. Expressions such as `a - 1` and `1 - 2` stay single entries.
*Regression.* `"1 2; 3 4"` and `"[1 2; 3 4]"` both give `det(A) = -2`.

## LINALG-003 — FFT lengths 8 and 16 were refused

*Symptom.* `linalg_fft` accepted only lengths 2 and 4.
*Cause.* The radix-2 recursion had a hard-coded depth guard of 2.
*Fix.* Any power of two from 2 to 16 is accepted; other lengths keep the
`linalg_fft_length` error.
*Regression.* Length-2 reference values; length-3 refused.

## LINALG-004 — a wide matrix was reported as rank deficient

*Symptom.* `linalg_qr` on a 2x3 matrix returned
`linalg_not_full_column_rank`, which suggests the columns are dependent. They
are not: a wide matrix has no reduced QR with more columns than rows.
*Fix.* The guard runs before the factorisation and reports
`linalg_requires_tall_matrix`.
*Regression.* `linalg_qr` on `"1, 2, 3; 4, 5, 6"`.

## LINALG-005 — int64 overflow surfaced as an anonymous error

*Symptom.* A determinant that overflows returned `ok=false` with an empty
`error_code`, so the app could not tell the user what happened.
*Cause.* `OverflowError` was not part of the `failFrom` mapping.
*Fix.* `topics.cpp` and the top-level handler in `api.cpp` map it to
`integer_overflow`.
*Regression.* The 3x3 `10^12` determinant reports `integer_overflow`.

## LINALG-006 — a diverging iterative solver returned a "solution"

*Symptom.* Jacobi/Gauss–Seidel on a matrix where the iteration diverges
returned `x` with a warning. The vector is not the solution of `A x = b`.
*Fix.* Divergence and non-convergence are errors
(`linalg_iterative_diverged`, `linalg_iterative_not_converged`); a presented
vector is always a converged one.
*Regression.* `"14, 8; 8, 2"` with `rhs "-6; -5"` is refused.

## LINALG-007 — power iteration could return a non-eigenpair

*Symptom.* On some matrices the returned `(lambda, v)` did not satisfy
`A v = lambda v` at the printed precision.
*Fix.* The iteration restarts from the coordinate vectors, and the pair is only
presented when `||A v - lambda v||` is below 1e-8; otherwise the answer is
`linalg_power_iteration_not_converged`.
*Regression.* `"0, 5, -6; 5, -6, -3; -6, -3, 0"` converges and certifies.

## LINALG-008 — irrational and complex spectra were refused

*Symptom.* `linalg_diagonalize` returned `linalg_eigenvalues_not_rational` for
`"1, 2; 3, 4"`, although the matrix is diagonalisable over the reals.
*Fix.* A verified numeric diagonalisation: Durand–Kerner roots, a complex RREF
for the eigenvectors, and `A P = P D`, `det P != 0` certificates in complex
arithmetic. `P`, `D` and `P^{-1}` are carried as decimals (`cP`, `cPinv`,
`cValues`) so later steps stay numeric.
*Regression.* `"1, 2; 3, 4"` diagonalises with both checks; the defective
`"1, 1; 0, 1"` is still refused.

## LINALG-009 — a decimal coefficient was read as zero by the evaluator

*Symptom.* Results that mixed exact and numeric work (matrix exponential,
eigenvector components) printed correctly but evaluated to 0 in the numeric
checker, so the certificate silently passed or failed for the wrong reason.
*Cause.* `approxEx` emitted a bare `Sym("0.42…")`; the AST has no float node,
and `evalReal` treats an unknown symbol as 0.
*Fix.* Decimals are `Fn("decimal", {Num(Rational), Num(digits)})`, which
`evalReal` reads through the wrapped rational.
*Regression.* Covered by every numeric certificate (matrix exponential,
diagonalisation, power iteration).

## LINALG-010 — the matrix exponential had a sign error on conjugate pairs

*Symptom.* For a real matrix with a complex conjugate pair the `sin` term of
`e^{At}` had the wrong sign in some entries, so the closed form did not match
`e^{At}` numerically.
*Cause.* The sign was taken from whichever eigenpair the factorisation listed
first; `b = |Im lambda|` was combined with coefficients whose imaginary parts
change sign with the order.
*Fix.* The pair is ordered by the sign of the imaginary part before the
`cos`/`sin` coefficients are formed.
*Regression.* `linalg_matrix_exp` is checked against an independent
scaling-and-squaring exponential at `t = 0, 0.3, -0.5`.

## LINALG-011 — the numeric diagonalisation certificate was a false negative

*Symptom.* `A P = P D` and `P D^k P^{-1} = A^k` were reported false for
numeric `P`, although the matrices were right.
*Cause.* `matricesEqual` is exact structural equality, and `evalReal` drops the
imaginary part of a complex entry.
*Fix.* Numeric diagonalisations are certified in complex arithmetic
(`multiplyComplex`, `cP`/`cPinv`); exact ones keep `matricesEqual`.
*Regression.* `linalg_power` on a 4x4 matrix with a complex pair.

## LINALG-012 — a product of rationals overflowed before it could cancel

*Symptom.* `linalg_gram_schmidt` on four 6-component vectors and
`linalg_positive_definite` on an ordinary 6x6 integer matrix returned
`integer_overflow`.
*Cause.* `Mul` multiplied numeric factors pairwise. The unit-length check
squares a normalised vector `(a/C)·sqrt(M)`, so `(a/C)² = a²/C²` was formed
first and exceeded int64 (`C = 24 875 142 370`, `C² ≈ 6.2e20`) even though the
complete product `a²·M/C² = a²/C` is small. The same pattern appears in the
Cholesky inner products.
*Fix.* `Mul` collects every numeric factor (including a power that collapses to
a number, e.g. `sqrt(3)·sqrt(3) = 3`) and reduces the whole product once in a
128-bit accumulator (`productOfRationals`).
*Regression.* The 4x6 Gram–Schmidt case and the 6x6 Cholesky case, both exact
and both certified.

## LINALG-013 — `(a/C)²` was evaluated on its own inside a product power

*Symptom.* Same overflow as LINALG-012 on the path where `Pow` distributes an
integer power over a product.
*Cause.* `Pow(Mul(...), 2)` raised each rational factor separately, so the
rational part overflowed before the radicand could cancel it.
*Fix.* A rational factor with a small positive integer exponent is repeated in
the product instead, so the single reduction of LINALG-012 sees all factors.
*Regression.* Covered by the Gram–Schmidt case.

## LINALG-014 — factoring a 6x6 characteristic polynomial overflowed

*Symptom.* `linalg_power` on a 6x6 integer matrix returned `integer_overflow`
although the answer is a small integer matrix.
*Cause.* `factorMonic` multiplies coefficients while searching for rational
roots; for a degree-6 characteristic polynomial those intermediates exceed
int64 before the roots are found.
*Fix.* A factorisation overflow falls back to the verified numeric
diagonalisation, which produces the same exact integer `A^k` through repeated
multiplication.
*Regression.* The 6x6 `A^3` case with the exact first row `83, -59, -98`.

## LINALG-015 — the displayed `P D^k P^{-1}` overflowed on decimals

*Symptom.* The same 6x6 power failed later, in `Add`, while building the
diagonalisation step.
*Cause.* With a numeric diagonalisation, `P` and `P^{-1}` hold decimal
approximations; multiplying three of them expands their rational denominators
past int64.
*Fix.* For a numeric diagonalisation the step is built from the complex factors
(`cP·D^k·cPinv`) and printed as decimals; the exact integer product remains the
answer.
*Regression.* The 6x6 `A^5` case with `power = 5`.

## LINALG-016 — power iteration returned a non-dominant eigenvalue

*Symptom.* For `"8, -2, 1; -2, 8, 1; 1, 1, 4"` the engine returned
`lambda = 6.732` although the dominant eigenvalue is 10.
*Cause.* The first start vector `(1, 1, 1)` is orthogonal to the dominant
eigenvector `(1, -1, 0)`, so the iteration converged to the next eigenvalue and
the loop stopped at the first converged attempt.
*Fix.* Every attempt is a valid eigenpair, so the converged one with the largest
magnitude wins. The iteration budget was raised to 4 000 steps and the
acceptance residual to 1e-5 (eight printed digits).
*Regression.* `"8, -2, 1; -2, 8, 1; 1, 1, 4"` returns `lambda_1 = 10`.

## LINALG-017 — power iteration hid a tied dominant pair

*Symptom.* For `"-2, 0, 0; 0, -8, -7; 0, -7, 8"` the engine returned
`lambda = -2`, a genuine eigenpair but not the dominant one (the dominant
magnitudes tie at 10.63 with opposite signs).
*Cause.* Power iteration cannot separate eigenvalues of equal magnitude, and
the only converged attempt was the exact coordinate eigenvector `e_1`.
*Fix.* The spectral radius is computed from the characteristic polynomial
(Durand–Kerner). When `|lambda|` is below it, the answer is
`linalg_power_iteration_not_converged` with the tie explained, never a lesser
eigenpair.
*Regression.* The `-2, -8, -7` case is refused; `"2, 1; 1, 2"` still returns 3.

## LINALG-018 — 19-digit int64 entries were rejected

*Symptom.* `linalg_det` on the 1x1 matrix `4611686018427387904` (2^62) returned
`linalg_entry_invalid`, and the required near-2^63 overflow tests could not run.
*Cause.* The lexer refused any integer with more than 18 digits.
*Fix.* Up to 19 digits are passed to `stoll`, which still rejects anything out
of int64 range with `number_too_large`. The arithmetic then decides whether the
result overflows.
*Regression.* 2^62 parses exactly; `(2^62)²` reports `integer_overflow`.

## Policy changes made with the fixes

- The exact workbenches accept 1x1–6x6 (LINALG-001).
- `linalg_qr` distinguishes "needs a tall matrix" from "columns dependent"
  (LINALG-004).
- A divergent or non-converged iterative solver is an error, not a warning
  (LINALG-006).
- A numeric diagonalisation is reported as decimals and certified in complex
  arithmetic; exactness is kept whenever the spectrum is rational (LINALG-008,
  LINALG-011, LINALG-015).
- Power iteration either returns the dominant eigenpair or refuses
  (LINALG-016, LINALG-017).

## Harness corrections (not engine bugs)

The first runs failed for oracle reasons; each was verified by hand before the
harness was changed:

- The engine prints the imaginary unit as a bare `i` (`3i`, `4.65 - 4.58i`);
  the harness now maps it to SymPy's `I` with an explicit product.
- `linalg_orthogonal_complement` returns `rows - rank(A)` vectors orthogonal to
  the *columns*, i.e. `A^T v = 0`; the harness checked the wrong side.
- `A P = P D` for a numeric diagonalisation needs a tolerance, and complex
  eigenvalues need a complex sort key.
- `linalg_iterative` was fed matrices that were not diagonally dominant, where
  divergence is the correct engine answer; the harness now builds a strictly
  diagonally dominant matrix and checks a separate divergent case.
- `sympy.Matrix.exp()` on a 3x3 integer matrix hangs; the matrix exponential is
  verified numerically against a scaling-and-squaring exponential.
- `sympy.fft` uses the opposite sign convention; the DFT is spelled out.
- The engine prints six significant digits for norms and eight for vectors, so
  the harness compares at display precision (1e-4 and 1e-5).

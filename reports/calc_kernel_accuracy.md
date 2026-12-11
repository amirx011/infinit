# General Calculator Kernel — Accuracy Report

Status: Step 1 (kernel skeleton) and the Gruntz limit engine are complete.
Last measured: 2026-12-11, engine `calc_kernel/2`, corpus
`core/calc_kernel/test/limits_corpus.py`.

## Limits (Gruntz)

- Corpus: 115 limits, all inside the general-calculator contract (no numeric
  fallback, every answer either exact or explicitly marked without a closed
  form).
- Oracle: SymPy `limit()` with the real principal branch, used only by the
  development script; the kernel never calls SymPy.
- Result: **115 / 115 = 100 %**.
- Command:

  ```
  cmake --build core/build --target calc_kernel_query
  python3 core/calc_kernel/test/limits_corpus.py
  ```

### Coverage

| Family | Examples |
| --- | --- |
| Rational and polynomial growth | `(3x^2+2x+1)/(x^2-5)`, `(x+1)^10/(x^10-1)` |
| `0/0` at finite points | `sin(x)/x`, `(1-cos x)/x^2`, `(tan x - x)/x^3` |
| Exponential dominance | `exp(x)/x^100`, `x^100/exp(x)`, `x^2 exp(-x)` |
| Power-exponential | `(1+1/x)^x`, `x^(1/x)`, `exp(x)/x^x` |
| Radical differences | `sqrt(x+1)-sqrt(x)`, `x-sqrt(x^2+1)` |
| Oscillation | `sin(x)`, `x sin(x)`, `sin(x)+cos(x)` → `dne.oscillating` |
| One-sided and finite points | `1/x` at `0±`, `tan(x)` at `pi/2-` |

The single case where the oracle disagrees with the kernel is
`(1+1/x)^(x^2)` as `x -> -oo`: SymPy reports `oo`, the correct value is `0`
(the base is below one and the exponent grows), and the corpus pins the
mathematically correct expectation.

### Fixes that brought the corpus from 60 % to 100 %

- `compare` now treats any infinite log-ratio as `a > b` (SymPy semantics),
  which selects the exponentially decaying term as the MRV class instead of
  dropping it.
- `exp(g)` with `g -> ±oo` is a single MRV atom; merging it with `mrv(g)`
  previously rewrote `exp(x)/x^100` into an essential singularity.
- `powsimp`-style normalization keeps `exp(-x)` as an exponential rather than
  `1/exp(x)`, so the MRV set is correct.
- The series engine factors the *leading* term for rational powers and for
  negative integer powers, so `(1 + 1/w)^(1/2)` and `tan(x)` at a pole expand
  instead of dividing by the constant term.
- `tan`, `cot`, `sec` and `csc` series are built from exact `sin`/`cos` series.
- Bounded oscillatory factors are replaced by a fresh dummy; a result that
  still depends on the dummy is reported as `dne.oscillating`.  This yields
  `(x+sin x)/(x-sin x) -> 1` and `sin(x)/x -> 0` without special-casing.
- `splitTopLevelCall` now requires the matching parenthesis to close at the
  end of the text, so `sqrt(x+1) - sqrt(x)` is parsed as an expression rather
  than as a `sqrt` call with a broken argument.

## Kernel contract tests

`core/build/calc_kernel/calc_kernel_test`: 38 / 38 checks pass.  They cover
the strict-exact policy guard, MathIR/JSON round-trip, radicals, integer
factorization, exact solving, limits, derivatives, integrals and the
matrix/ODE bridge.

The full C++ suite (`ctest` in `core/build`) passes 272 / 272 tests.

## Rules for future corpora

- Keep every case inside the shipped capabilities; document any oracle
  disagreement with a comment instead of silently relaxing the expectation.
- A failure is acceptable only when it returns `closed_form = false` plus a
  diagnostic code; a wrong closed form fails the corpus.
- Report `passed / total`, the failing list and the accuracy percentage in
  this file whenever a plugin changes.

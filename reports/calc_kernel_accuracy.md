# General Calculator Kernel — Accuracy Report

Status: steps 1–8 of `docs/general_calculator_v2.md` are implemented, and the
code-audit follow-up below is complete.
Last measured: 2026-12-11, engine `calc_kernel/2`.

Every corpus runs against the kernel through `calc_kernel_eval_json`; SymPy is
used only by the development scripts as an oracle and is never linked into the
shipped library.  A case passes only when the answer is exactly equivalent to
the oracle.  A plugin may instead report `closed_form = false` with a
diagnostic code, which counts as an honest result, never as a wrong answer.

## Limits (Gruntz)

- Corpus: 134 limits, `core/calc_kernel/test/limits_corpus.py` (one case is
  skipped by the oracle).
- Result: **133 / 133 = 100 %**.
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
| Inverse trig and hyperbolic | `atan(x)` at `±oo`, `tanh(x)` at `±oo`, `erf(x)` at `±oo` |
| Logarithm differences | `ln(x) - ln(x+1)` → 0 |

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
- `ln` of a Laurent series keeps its leading `-m ln w` term instead of
  dividing by a constant that is not present; this makes
  `ln(x) - ln(x+1)` cancel to `-w` and gives 0.
- `atan`, `tanh`/`coth` and `erf` series handle an argument with a pole at
  `w = 0`: `atan(u) = sign(u) pi/2 - atan(1/u)`, `tanh -> ±1`, `erf -> ±1`.
- A finite point is treated as continuous when the substituted expression is a
  closed constant (`asin(1)`, `erf(1)`) with a finite real value; functions
  with poles (`tan(pi/2)`) are excluded.

## Integrals

- Corpus: 100 indefinite integrals, `core/calc_kernel/test/integrals_corpus.py`.
- Oracle: SymPy `integrate()` and `simplify(diff(F) - f) == 0`.
- Result: **100 / 100 = 100 %**.
- `abs(...)` is dropped in the oracle only: it changes the branch of the
  antiderivative, not its derivative.

### Coverage

| Family | Examples |
| --- | --- |
| Power and polynomial | `x^5`, `(x^2+1)/x`, `x^3/(x^2+1)` |
| Rational partial fractions | `1/(x^3+1)`, `1/(x^2+4x+13)`, `(2x+3)/(x^2+4x+13)` |
| Radicals and quadratics | `sqrt(4-x^2)`, `1/sqrt(4-x^2)`, `1/(1+x^2)^2` |
| Trig powers and products | `sin(x)^4`, `sin(x)^2*cos(x)^2`, `tan(x)^3` |
| Product-to-sum | `sin(2x)cos(3x)`, `sin(x)sin(3x)`, `exp(x)cos(2x)` |
| Reciprocal trig | `sec(x)^3`, `1/sin(x)`, `1/(1+cos x)`, `1/(1-cos x)` |
| Exponential and logarithm | `x*exp(-x^2)`, `exp(x)/(1+exp(x))`, `ln(x)/x^2` |
| Hyperbolic | `sinh(x)^2`, `cosh(x)^2` |
| Inverse trig and parts | `atan(x)`, `asin(x)`, `x*atan(x)` |
| Odd-square substitution | `x/(1+x^4)` → `1/2 atan(x^2)` |

The integrator gains product-to-sum identities, the `u = x²` substitution for
`x·R(x²)`, half-angle entries for `1/(1 ± cos u)`, a hyperbolic rewrite
through exponentials, and the corrected repeated-quadratic reduction that made
`integral(1/(1+x^2)^2, x)` differentiate back incorrectly.

## Definite integrals

- Corpus: 35 definite integrals, `core/calc_kernel/test/integrals_definite_corpus.py`.
- Oracle: SymPy `integrate(f, (x, a, b))` compared at 30 digits; divergent cases
  must be reported as `integral.divergent`.
- Result: **35 / 35 = 100 %**.
- Covers polynomial, rational and radical integrands, `exp(-x^2)` over the
  real line, logarithmic singularities (`ln x` on `(0,1)`), interior poles,
  endpoint poles and infinite bounds.
- `int(1/x, x, 0, 1)` and `int(tan x, x, 0, pi/2)` are divergent;
  `int(ln x, x, 0, 1) = -1` and `int(exp(-x^2), x, -inf, inf) = sqrt(pi)`.
- Even quartics over the reals: `x^4 + b x^2 + c` with `b^2 < 4c` factors as
  `(x^2 + p x + q)(x^2 - p x + q)`, which makes `1/(x^4+1)` and
  `x^2/(x^4+1)` elementary and exact.

## Trigonometric simplification (Fu)

- Corpus: 48 identities, `core/calc_kernel/test/trig_corpus.py`.
- Oracle: SymPy `simplify(trigsimp(answer - input)) == 0` with a numeric
  cross-check.
- Result: **48 / 48 = 100 %**.
- Rules: Pythagorean, double-angle, phase shifts by `pi`/`pi/2`, product-to-
  sum, tangent/secant/cosecant rewrites, special angles, and the cost-guided
  RL1/RL2 pipeline.  Numeric simplification now yields to the Fu plugin when
  the input contains trigonometric functions.

## Equations and inequalities

- Corpus: 126 cases (73 equations, 53 inequalities),
  `core/calc_kernel/test/equations_corpus.py`.
- Oracle: SymPy `solveset(..., domain=Reals)` for finite solution sets and
  `solve_univariate_inequality` sampled at rational points for interval sets.
  Roots that only exist on a complex branch of `log`/`sqrt` are rejected in the
  oracle, because they are not real solutions.
- Result: **126 / 126 exact and correct, 0 wrong**.  `x^3 - 3x + 1` is an
  exact trigonometric form that SymPy leaves as a ConditionSet, so its three
  roots are verified by substitution instead of set equality.
- Command:

  ```
  cmake --build core/build --target calc_kernel_query
  python3 core/calc_kernel/test/equations_corpus.py
  ```

### Coverage

| Family | Examples |
| --- | --- |
| Polynomial and biquadratic | `x^3 - x`, `x^4 - 5x^2 + 4`, `x^4 - 10x^2 + 1` |
| Rational equations | `(x-1)/(x+2) = 0`, `1/(x-2) + 1/(x-3) = 0` |
| Radicals | `sqrt(x) = x - 3`, `sqrt(x^2 + 9) = x + 1` |
| Exponential and logarithm | `2^x = 8`, `log(x,10) = 3`, `ln(1/x) = 1` |
| Absolute value | `abs(x-1) = 3`, `abs(2x+1) = 5` |
| Polynomial inequalities | `x^3 - x <= 0`, `(x-1)^2 <= 0` |
| Rational inequalities | `1/x < 2`, `(x-1)/(x+2) >= 0` |
| Absolute value inequalities | `abs(x) < 2`, `2abs(x)+1 <= 5`, `abs(2x+1) > 5` |
| Irrational boundaries | `x^2 - 2 < 0`, `abs(x^2-2) < 1`, `1/(x^2-2) < 0` |

Improvements in this round:

- Rational inequalities use a sign chart over the numerator zeros and the
  denominator poles; poles are never included, zeros are included exactly for
  `<=`/`>=`, and isolated solution points merge with their intervals.
- `<=` and `>=` are parsed as one relation; the old operator scan preferred the
  rightmost spelling, so `<` won over `<=` and the right-hand side failed.
- `|u| = c` splits into `u = ±c`; a negative right-hand side is reported as the
  empty set.
- Trigonometric equations now cover powers (`cos(x)^2 = 1/4`), homogeneous
  `a sin(u) + b cos(u) = 0`, exact special angles (`tan(x) = sqrt(3)`), and
  out-of-range values (`sin(x) = 2` → empty).
- Logarithm equations handle arbitrary bases and reciprocals: `log_b(x) = k`
  becomes `x = b^k`, `ln(1/x) = 1` becomes `x = 1/e`, and equal log atoms are
  merged before solving.
- Biquadratic polynomials go through `u = x^2` when the quartic formula has no
  rational root.
- `|u| < k` and its three variants reduce to `u^2` compared with `k^2`, so the
  exact sign chart handles `abs(x) < 2`, `2abs(x)+1 <= 5`, `abs(2x+1) > 5`
  and `abs(x^2-1) <= 3`; a negative bound gives the empty set or all reals and
  a zero bound keeps the isolated point.
- Critical points no longer have to be rational.  `factorPolynomial` splits
  the polynomial over Q into linear/quadratic (and cubic) factors, so
  `x^2 - 2 < 0` returns `(-\sqrt{2},\sqrt{2})` and
  `abs(x^2-2) < 1` returns `(-\sqrt{3},-1) \cup (1,\sqrt{3})`.
  A Sturm sequence counts the distinct real roots first; if the exact
  factorisation cannot account for every one of them the kernel reports
  `exact.unsupported_inequality` instead of emitting a partial chart.
- Interval signs come from the leading coefficient and root multiplicities, so
  even-multiplicity roots become isolated points (`(x^2-2)^2 <= 0` gives
  `{-\sqrt{2}} \cup {\sqrt{2}}`) without floating-point probes.
- A top-level exception guard turns any internal limit into
  `closed_form = false` instead of terminating the host process.

## Exact sums

`sum` is exact: geometric series and the even p-series (Basel ζ(2), ζ(4),
ζ(6), ζ(8)) on an infinite range, and Faulhaber/Bernoulli sums for finite
polynomial ranges.  `sum(1/n^3, n=1, inf)` and other cases without a closed
form report `closed_form = false` and `exact.no_closed_form_sum`; they are
never replaced by a numeric partial sum.

## Code-audit follow-up

A technical audit of `core/calc_kernel` reported six mathematical bugs, four
routing problems and several edge cases.  All of them are fixed and covered by
contract tests or corpus cases:

| Finding | Fix |
| --- | --- |
| `simplifyRadicals` treated integer powers as roots | The branch now matches `n == 1 && d > 1`; `9^2 = 81` and `8^(1/3) = 2`. |
| Negative powers lost their exponent in rational splitting | `splitRationalFactors` keeps `base^k`, so `1/(x-1)^2 < 0` is empty and `apart(1/(x-1)^2)` is unchanged. |
| `partialFractions` used `x`, `x^2` as the quadratic numerator basis | It now uses `1`, `x`; `apart(1/(x*(x^2+1))) = 1/x - x/(x^2+1)`. |
| Special angles were applied to raw radians | The table runs only when the argument is a rational multiple of `pi`; `sin(pi/6) = 1/2` but `sin(1/6)` and `cos(1/2)` stay symbolic.  The implementation now covers the full circle through quadrant symmetry. |
| Trig periods ignored the argument slope; `solveCubic` had a dead read | The step is `period / slope`; `sin(2x) = 1/2` returns `pi*k` families.  The dead line is gone. |
| Gruntz expanded negative powers with leading term zero at first order only | The binomial path is used for every leading term; `((1/(1+1/x))-1+1/x)x^2 -> 1` and the squared variant `-> 3`. |
| `apart` was not routed to `partial_fractions` | Explicit mapping added. |
| `product` was advertised but unhandled; `product_matrix` was dead | `product` is implemented (finite products, constant powers, `n!`) and reports `exact.no_closed_form_product` otherwise; `product_matrix` is an alias of `multiply`. |
| `NumberTheoryPlugin` swallowed every non-trig `simplify`, leaving the polynomial simplify branch unreachable | It now handles only constants and root calls; algebraic expressions reach `PolyAlgebraPlugin`. |
| `abs(u) >= 0` returned all reals without checking the domain | The sign chart runs on `u^2`; `abs(1/x) >= 0` is `(-inf,0) union (0,inf)`. |
| Registry and parsing were rebuilt per request | The registry is one immutable static; `parseInput` has a per-thread one-entry cache. |
| Determinant was `O(n!)` and inverse called it `n^2` times | Bareiss fraction-free elimination and Gauss-Jordan inversion, both `O(n^3)` and exact. |
| Non-polynomial singularities were missed in definite integrals | `tan/cot/sec/csc` poles and logarithm zeros are collected exactly; the integrand and antiderivative are checked by one-sided limits.  `int(tan x, 0, pi)` is divergent, while `int(1/sqrt(x), 0, 1) = 2` still converges.  Semi-infinite ranges with an unbounded trig argument are divergent. |
| Gruntz dummy counter was process-global | It is `thread_local`. |
| The query tool built JSON by string concatenation | It uses `detail::quoteJson`. |
| Rational overflow could escape from Sturm/factorisation | Overflow is caught in the inequality path and reported as `exact.unsupported_inequality`; rational arithmetic itself is checked. |

### Round-2 audit follow-up

A second review found three remaining critical bugs and six edge cases.  All
are fixed and pinned by the round-2 guards in `test_main.cpp`:

| Finding | Fix |
| --- | --- |
| Gruntz still had a separate `lead == 0` branch that truncated `n <= -2` expansions | The full binomial expansion is used for every leading term, zero or not.  `((1/(1+e^-x))-1+e^-x)e^{2x} -> 1` and the squared variant `-> 3`. |
| `sqrt(-4)` became `0` because `simplifyIntegerRoot` returned `nullptr` | An even root of a negative number now stays symbolic; `sqrt(-4)` is returned unchanged. |
| Interior poles were skipped when either bound was infinite | `denominatorRoots` accepts infinite bounds and caps trig enumeration; `int(1/x^2,-inf,inf)` and `int(1/(x-1)^2,0,inf)` are divergent, while `int(1/(1+x^2),-inf,inf)` still converges. |
| `product` mishandled empty ranges, a mojibake infinity literal and compound symbolic bounds | Empty ranges return `1` first; the infinity check uses the real `∞`; a symbolic upper bound must be a plain identifier, so `product(2,k,1,n+1)` reports `exact.no_closed_form_product`. |
| `apart` treated the `-1/2` exponent of `1/sqrt(x)` as `-1` | Only negative integer exponents enter the denominator walk; `apart(1/sqrt(x)) = 1/sqrt(x)`. |
| A negative trig slope printed a negative period step; `solveCubic` kept a dead `22/7` line | The printed step uses `|slope|`; the dead rational assignment is removed. |
| `lessRational` compared through `double` and `piMultiple` accepted `pi^2` | Rationals compare with the exact `operator<`; `piMultiple` requires exactly one factor of `pi`, so `sin(pi^2/6)` stays symbolic. |
| `determinant` left a sign multiplication unsimplified and `inverse` recomputed the determinant | The sign is simplified and `inverse` relies on `invert()`'s own singular/non-square detection. |

### Round-3 audit follow-up

The third review confirmed every round-2 fix and found two regressions in the
new `calculus.cpp` code plus one dead loop:

| Finding | Fix |
| --- | --- |
| `approx(inf)` returned `0`, so semi-infinite bounds were treated as zero | `boundValue` maps `±inf` to real infinities.  `int(1/(x-1/2)^2,1,inf) = 2` and `int(1/(x+1)^2,-inf,-2) = 1` no longer report a false divergence; the limit direction follows the real interval. |
| An unhandled symbolic product upper bound left `last = 0` and returned `1` | The finite loop is now guarded by `infinite || symbolicUpper`; `product(k^2,k,1,n)` and `product(k,k,2,n)` report `exact.no_closed_form_product`, while `product(k,k,1,n) = n!` is unchanged. |
| `seriesSinCos` computed an unused `sv` power loop | The dead loop and its unused `sinv`/`cosv` maps are removed. |

### Pre-integration contract

The final checklist added two boundary fixes and the FFI hardening required
before the Dart integration:

| Item | Result |
| --- | --- |
| Reversed bounds | `loDir` compares the real `hi > lo`, so `int(ln x, 1, 0) = 1` approaches `0` from inside the interval. |
| `std::stoll` trailing text | Both `sum` and `product` require `used == upperTrim.size()`; `product(k,k,1,2*n)` and `sum(n,n=1,2*k)` report an honest no-closed-form code instead of silently truncating to 2. |
| C ABI exception firewall | `calc_kernel_eval_json` catches `std::exception` and everything else and returns `kernel.internal_exception` / `kernel.unknown_exception` JSON; no exception can cross `extern "C"`. |
| Null / empty request | A null or empty request returns `calc.bad_request` JSON instead of dereferencing. |
| Stable UI contract | Every response has `next_actions` (empty on errors); every step carries both `rule` and `rule_id`, and diagnostics are locale-independent codes. |

## Kernel contract tests

`core/build/calc_kernel/calc_kernel_test`: **158 / 158** checks pass.  They cover
the strict-exact policy guard, MathIR/JSON round-trip, radicals, integer
factorization, exact solving (polynomial, exponential, logarithmic, absolute-value,
trigonometric image sets), rational inequalities, limits, derivatives,
integrals, exact sums and products, trigonometric identities and special
angles, repeated poles, determinant/inverse algorithms, and the matrix/ODE
bridge.

## Packaged build

The Linux release bundle was rebuilt from the current sources and packaged as a
tar.gz, a `.deb`, an RPM and an AppImage.  In the packaged tree,
`usr/lib/infinit/lib/libodecore.so.0` exports `calc_kernel_eval_json`,
`calc_kernel_free_string` and `calc_kernel_version`; a ctypes call into that
packaged copy answers `x^2 - 2 < 0` with `(-\sqrt{2},\sqrt{2})`.  The runner
has no unresolved shared objects.  `scripts/audit/check_packaging.sh` makes
both facts a regression check for future bundles.

The full C++ suite (`ctest` in `core/build`) passes **272 / 272** tests.
The scanner suite (`ctest` in `scanner/build`) passes **3 / 3** tests.
The Flutter suite (`flutter test` in `app/`) passes **619** tests with 19
skipped, and `flutter analyze` is clean.

## Application migration

- The universal field calls `calc_kernel_eval_json` directly through the Dart
  FFI bridge; `ode_solve` is used only by the named workbenches.
- The Architecture 1 `mode: "solve"` dispatcher and its algebraic/trig
  fallback helpers are removed.  `mode: "general"` projects the kernel JSON
  onto the existing result contract; `mode: "document"` is gone.
- Factored answers keep their shape, matrices keep their literal grid, and
  set-valued answers (trig image sets, inequalities) carry their exact LaTeX.
- Missing closed forms surface as `error.no_closed_form` in all six shipped
  locales (`en`, `fa`, `de`, `es`, `fr`, `ru`).

## Rules for future corpora

- Keep every case inside the shipped capabilities; document any oracle
  disagreement with a comment instead of silently relaxing the expectation.
- A failure is acceptable only when it returns `closed_form = false` plus a
  diagnostic code; a wrong closed form fails the corpus.
- Report `passed / total`, the failing list and the accuracy percentage in
  this file whenever a plugin changes.

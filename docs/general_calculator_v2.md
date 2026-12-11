# General Calculator — Architecture 2 implementation plan

Status: steps 1–8 implemented
Owner: core + app
Source design: `Infinit Lab General Calculator Architecture.md` (Architecture 2)

## 1. Contract

The General Calculator is a separate kernel with its own request/response
contract.  It is built from `core/calc_kernel` and speaks one C ABI:

```c
const char* calc_kernel_eval_json(const char* request_json);
void        calc_kernel_free_string(const char* ptr);
```

The kernel enforces the exact-first policy structurally:

- `PrecisionMode::StrictExact` is the default.
- `SolverRegistry::dispatch` rejects any outcome that reports
  `numeric_only = true` with `policy_violation.numeric_blocked_in_general_calc`.
- A plugin may only return `closed_form = false` together with a diagnostic
  code; it must never substitute an approximation.

`ode_solve` keeps its existing behaviour.  The kernel does not change any
existing odecore entry point or result contract.

## 2. Placement and build isolation

```
core/calc_kernel/
  include/calc_kernel/ir/          MathIR and JSON/LaTeX codec
  include/calc_kernel/core/        policy, proof tree, plugin, registry
  include/calc_kernel/plugins/     plugin declarations
  src/                             kernel, plugins, exact algorithms
  test/                            kernel-only tests and accuracy corpus
```

- `calc_kernel` is a standalone static library with its own include tree.
- The kernel's translation units are also linked into `libodecore` so the
  shipped desktop/Android bundle keeps one native dependency.  This is a
  packaging decision only; the C ABI, policy and registry stay separate.
- The kernel reaches the existing exact engine through one adapter
  (`ode_bridge`).  New general-calculator algorithms live in the kernel and
  operate on the IR; they do not call the numeric limit/quadrature paths.

## 3. Steps

### Step 1 — Kernel skeleton
- MathIR node, JSON request/response codec, LaTeX serializer.
- `EvalContext`, `PrecisionMode`, `ProofTree`, `ISolverPlugin`,
  `SolverRegistry`.
- C ABI and an empty priority registry.
- Tests: policy blocks numeric outcomes, JSON round-trip, unknown action.

### Step 2 — Exact arithmetic and polynomial algebra  ✅
- Extended GCD, deterministic Miller–Rabin, Pollard's Rho/Brent.
- Radical denesting and `n^(1/k)` normalization.
- Univariate rational polynomials, subresultant GCD, Yun square-free
  decomposition, rational-root factorization, exact partial fractions.
- Tests against known identities and SymPy-generated expectations.

### Step 3 — Exact solveset  ✅
- Linear/quadratic/cubic/quartic exact roots; biquadratic `u = x^2`
  fallback; Abel–Ruffini diagnostic for irreducible quintics.
- Domain filtering for rational, radical, absolute-value, exp/log equations.
- Log equations merge equal atoms and solve arbitrary bases
  (`log_b(x) = k`, `ln(1/x) = k`).
- Sign chart over numerator zeros and denominator poles for rational
  inequalities; `<=`/`>=` parsed as one relation; isolated points merge with
  their intervals.
- Absolute value inequalities reduce through `u^2` vs `k^2` to the same sign
  chart (`abs(x) < 2`, `abs(x^2-1) <= 3`).
- Rational polynomials are factored over Q into exact linear/quadratic factors,
  so critical points may be radicals: `x^2 - 2 < 0` gives
  `(-\sqrt{2},\sqrt{2})` and `1/(x^2-2) < 0` uses irrational poles.  A Sturm
  root count certifies completeness before a set is emitted; signs follow from
  the leading coefficient and root multiplicities, not numeric probes.
- Trigonometric equations output `ImageSet`, including powers
  (`cos(x)^2 = c`), homogeneous `a sin(u) + b cos(u) = 0` and exact special
  angles.
- Corpus `core/calc_kernel/test/equations_corpus.py`: 126/126 exact, 0 wrong.
- Tests for extraneous roots and domain restrictions.

### Step 4 — Gruntz limits and series  ✅
- Rewrite to `x -> +oo`, MRV set, comparison, `rewrite` into `w`, leading
  Puiseux term, recursive decision.
- Series engine for exp/log expressions with exact rational coefficients.
- Oscillation diagnostics (`dne.oscillating`), two-sided mismatch.
- Corpus of at least 100 limits, measured against SymPy; target > 95%.
- Report the corpus and accuracy in `reports/calc_kernel_accuracy.md`.
- Done: 133/133 limits (100 %, one oracle skip).  `compare` treats any
  infinite log-ratio as `a > b`; `exp(g)` with `g -> ±oo` is one MRV atom;
  series factor the leading term for rational and negative integer powers;
  bounded oscillatory factors are squeezed through a dummy and rejected when
  the answer depends on it.
- Series also handle arguments with a pole: `atan`, `tanh`/`coth`, `erf`;
  `ln` of a Laurent series keeps its leading `ln w` so differences such as
  `ln x - ln(x + 1)` cancel exactly.

### Step 5 — Fu trigonometric simplification  ✅
- TR0–TR22 rules with the documented cost metric, RL1/RL2 pipelines and
  lower-cost selection.
- Tests for Pythagorean, product-to-sum, sum-to-product, double angle.

### Step 6 — Exact symbolic integration  ✅
- Rational integration with Hermite reduction and Rothstein–Trager.
- Rule tree for power, u-substitution, parts (LIATE), trig powers.
- Even quartics irreducible over Q (`x^4 + b x^2 + c`, `b^2 < 4c`) factor as
  `(x^2 + p x + q)(x^2 - p x + q)` with `q = sqrt(c)`, `p = sqrt(2q - b)`;
  symmetric partial fractions integrate `1/(x^4+1)` and `x^2/(x^4+1)`.
- `x^(k-1) R(x^k)` substitution for `k = 3..6`, covering `x^2/(1+x^6)`.
- Definite integrals check denominator roots inside the interval and poles
  exactly at a bound, so `int(1/x, 0, 1)` and `int(tan x, 0, pi/2)` are
  reported divergent, while convergent improper integrals keep their value.
- Endpoints are evaluated by continuity first, then by one-sided Gruntz
  limits; `asin`, `acos`, `atan`, `erf` have exact values at their bounds.
- Corpus `core/calc_kernel/test/integrals_definite_corpus.py`: 35/35 (100 %).
- Non-elementary results return `closed_form = false` with the integral node.

### Step 7 — Application migration  ✅
- Dart repository calls the kernel C ABI for the universal field.
- Remove the Architecture 1 intent dispatcher from `mode: solve`.
- Keep `ode_solve` workbenches untouched.
- Flutter tests: exact result, diagnostic card, follow-up chips.

### Step 8 — Hardening  ✅
- Done: ASan/UBSan kernel tests and JSON fuzz; TSan two-thread fuzz; the C ABI
  turns any internal exception into an honest `closed_form = false` result.
- Done: `docs/api.md` kernel section, architecture note.
- Done: accuracy report and final audit for steps 1–7.
- Done: definite-integral corpus (35/35) and the pole-aware series cases.
- Done: release packaging pass.  The Linux release bundle was rebuilt against
  the current `libodecore`, then packaged as tar.gz, .deb, RPM and AppImage.
  The packaged `lib/libodecore.so.0` exports `calc_kernel_eval_json`,
  `calc_kernel_free_string` and `calc_kernel_version`, and a smoke request
  (`x^2 - 2 < 0`) through that packaged library returns the exact interval.
  `scripts/audit/check_packaging.sh` now fails if the core library or the
  release bundle loses the kernel ABI or has an unresolved runner dependency.

### Audit follow-up  ✅
- Fixed the six mathematical findings: root/power branch in `simplifyRadicals`,
  negative-power splitting, quadratic numerator basis in `apart`, special
  angles restricted to rational multiples of `pi`, trig periods divided by the
  argument slope, and the `lead == 0` binomial series in Gruntz.
- Routing: `apart` maps to `partial_fractions`; `product` is implemented
  exactly for finite ranges, constant powers and factorials, and reports
  `exact.no_closed_form_product` otherwise; `product_matrix` aliases
  `multiply`; `NumberTheoryPlugin` no longer hides the polynomial simplify
  branch.
- Domain: `abs(u) >= 0` respects poles; definite integrals detect trig and log
  singularities, including interior poles, endpoints and semi-infinite ranges.
- Engineering: immutable static registry, per-thread parse cache, Bareiss
  determinant, Gauss-Jordan inverse, `thread_local` Gruntz dummies, quoted
  query JSON, and overflow reported as `exact.unsupported_inequality`.
- Regression coverage: 118/118 contract checks; all corpora remain at 100 %.

### Round-2 audit follow-up  ✅
- Gruntz uses the unified binomial expansion for every leading term, so
  negative integer powers with a zero leading term are exact.
- Even roots of negative numbers stay symbolic; `sqrt(-4)` is no longer `0`.
- Definite integrals check interior poles on infinite ranges as well, with a
  pole cap for huge intervals.
- `product` handles the empty range first, accepts only a simple identifier as
  a symbolic bound, and reads the real `∞` literal.
- `apart` only splits negative integer powers, so `apart(1/sqrt(x))` is
  unchanged.
- Negative trig slopes print a positive period step; exact rational
  comparisons and a single factor of `pi` guard the special-angle table.
- Regression coverage: 131/131 contract checks; all corpora remain at 100 %.

### Round-3 audit follow-up  ✅
- `boundValue` keeps `±inf` infinite instead of collapsing it to zero, so
  interior poles outside a semi-infinite interval no longer cause a false
  divergence and the endpoint limit direction is correct.
- Any unhandled symbolic product upper bound is rejected before the finite
  loop; `product(k^2,k,1,n)` and `product(k,k,2,n)` report
  `exact.no_closed_form_product` instead of returning `1`.
- The unused `sv` loop in `seriesSinCos` is removed.
- Regression coverage: 135/135 contract checks; all corpora remain at 100 %.

### Pre-integration hardening  ✅
- Reversed bounds use the real `hi > lo` direction: `int(ln x, 1, 0) = 1`.
- `sum` and `product` reject integer bounds with trailing text instead of
  truncating them with `std::stoll`.
- The C ABI has an exception firewall, a null/empty request guard, and returns
  heap JSON that `calc_kernel_free_string` can always release.
- Every response exposes `next_actions`; every step carries `rule` and a
  locale-independent `rule_id` alias.
- Regression coverage: 142/142 contract checks; all corpora remain at 100 %.

## 4. Accuracy measurement

Each algorithmic plugin owns a corpus file under `core/calc_kernel/test/`.
The runner prints `passed / total` and the failing case list.  A plugin is
considered complete only when its corpus is at or above 95% and every failure
is documented with a diagnostic code rather than a wrong closed form.

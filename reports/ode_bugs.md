# ODE bugs found and fixed

Phase 1 of `BUG_HUNT_AND_FIX_PLAN.md`. Every bug below has a regression test in
`core/test/test_ode_policy.cpp` (run by `ctest -R ode_policy`) and is covered by
the 406-equation labeled corpus in `python/bughunt/ode_corpus.py`.

Classification accuracy after the fixes: **406/406 = 100%** on the corpus
(`reports/ode_classification.md`), up from 90.8% before the first fix.

## ODE-001 — non-homogeneous constant-coefficient equations missing `y` used reduction of order

`y'' + y' = e^x`, `y''' + y'' = x + 1` and the whole family were solved by the
missing-`y` reduction (`p = y'`), producing the right answer through the wrong
method and skipping the complementary-solution-first structure the plan
requires.

Root cause: `solveHigherOrder` returned to `solveMissingDependent` before it ran
the linear classifier whenever `y` was absent.

Fix: a linear equation with constant coefficients takes the linear path even
when `y` is missing; the forcing is then handled by undetermined coefficients or
variation of parameters. `type_id` is now `linear_cc` and `method` names the
method that actually ran.

## ODE-002 — homogeneous constant-coefficient equations missing `y` also used reduction

Same root cause for `y'' - 3y' = 0` and `y'''' - y = 0`. The characteristic
equation is the direct explanation. Now `linear_cc` /
`characteristic_equation`.

## ODE-003 — variation of parameters refused non-elementary integrals

`y'' - y = tan(x)`, `sec(x)`, `ln(x)`, `1/x`, `e^x/x`, `1/(1+x^2)` all returned
`ok=false`. The implementation rejected a candidate as soon as `∫ y_i g / W`
was not elementary, so the exact-integral form the plan requires was never
produced.

Fix: keep the `Integral(...)` node, set `closed_form=false`, and verify the
candidate through the two algebraic equations `u_1' y_1 + u_2' y_2 = 0` and
`u_1' y_1' + u_2' y_2' = g`, which are exactly equivalent by the
variation-of-parameters theorem. Elementary cases (`y'' + y = sec(x)`) still
close.

## ODE-004 — non-homogeneous Cauchy-Euler equation missing `y` used reduction

`x^2 y'' + 2x y' = x^3` fell to the missing-`y` reduction although the equation
is Cauchy-Euler.

Fix: for variable-coefficient linear equations that miss `y`, try the
Cauchy-Euler solver before the reduction. Now `linear_higher` / `cauchy_euler`.

## ODE-005 — powers of sines and cosines were not eligible for undetermined coefficients

`y'' + y = cos(x)^2` was solved by variation of parameters, although the forcing
is a product of cosines and therefore UC-eligible. The same applied to
`sin^2`, `sin^3`, `cos^3` and `sin·cos`.

Fix: `reduceTrigPowers` rewrites them into single-frequency terms before the
trial form is built:
`cos^2 u = (1 + cos 2u)/2`, `sin^2 u = (1 - cos 2u)/2`,
`cos^3 u = (3cos u + cos 3u)/4`, `sin^3 u = (3sin u - sin 3u)/4`,
`sin u cos u = sin(2u)/2`.

## ODE-006 — the `method` field was empty for every non-numerical solve

Only the RK4 fallback set `method`, so the UI could not show a method badge.
`setSolution` now assigns a stable method name from the type, and the branches
that choose between two methods overwrite it (`undetermined_coefficients`,
`variation_of_parameters`, `cauchy_euler`, `special_function`,
`reduction_of_order`). The field is additive; `type_id` is unchanged.

## ODE-007 — a complex root pair rejected a residual that only cancels through an identity

*Symptom.* `y'' + y = 1/x`, `y'' + y = ln(x)` and `y'' + y = exp(x)/x` were
refused even though variation of parameters applies. The candidate rows
`u_1' y_1 + u_2' y_2` and `u_1' y_1' + u_2' y_2' - g` simplify to a multiple of
`sin(x)^2 + cos(x)^2 - 1`, which `simplify` does not reduce, so the
open-integral guard treated a correct Cramer row as a mismatch.

*Fix.* The symbolic zero check stays first; when it fails, the residual is now
also accepted if it is numerically zero at eight points (1e-6). A genuinely
wrong Cramer row stays visibly nonzero, so the theorem check is not weakened.
`closed_form` stays false and the exact `Integral(...)` node is kept.

*Regression.* `core/test/test_ode_policy.cpp` asserts all three equations solve
with `method = variation_of_parameters`, `closed_form = false` and an
`Integral(` node.

## What the corpus covers

| Family | Cases |
|---|---:|
| undetermined coefficients | 207 |
| separable | 43 |
| linear first order | 25 |
| constant-coefficient homogeneous (orders 2–6) | 24 |
| missing `y` | 20 |
| Bernoulli | 14 |
| variation of parameters | 14 |
| Cauchy-Euler | 13 |
| direct integration | 8 |
| notation variants | 8 |
| homogeneous first order | 4 |
| exact | 4 |
| missing `x` | 4 |
| Clairaut | 2 |

The corpus is generated from each equation's construction (roots, forcing
kind), so the label is known by construction. Where two methods are both
correct and documented (for example a Bernoulli equation that is also
separable), the corpus accepts both and the report says so.

## Not fixed here

- Constants are named `C`, `C2`, `C3` rather than `C1..Cn`. Changing that would
  break every existing test and the UI's LaTeX, so it is left as a separate
  compatibility decision.
- Initial-value problems are not part of the `ode` mode request; they live in
  the topic modes. They are not covered by this corpus yet.

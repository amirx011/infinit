# ODE method selection

The reader chooses a method deterministically. This document is the contract the
tests in `core/test/test_ode_policy.cpp` and the corpus in
`python/bughunt/ode_corpus.py` enforce.

## Dispatch order

`core/src/differential_equations/ode/api.cpp` classifies in a fixed order (using the
families in `first_order.cpp` and `higher_order.cpp`), because a shorter, more natural
explanation is preferred when several apply:

1. first order: separable, exact, linear, Bernoulli, homogeneous, exact with an
   integrating factor, Riccati, affine/linear substitutions, quadrature;
2. higher order: direct integration, autonomous quadratic, then the linear
   classifier.

The linear classifier never sends a constant-coefficient equation to reduction
of order. Reduction is used only when the equation is not linear, or when the
coefficients are variable and no direct method applies.

## Linear equations

For `a_n y^(n) + ... + a_0 y = g(x)`:

1. **Complementary solution first.** Constant coefficients: characteristic
   equation, with multiplicity handling for real, repeated and complex roots.
   Cauchy-Euler: the `x^r` substitution and the same three root cases.
2. **Undetermined coefficients** when the coefficients are constant (or the
   equation is Cauchy-Euler after `x = e^u`) and the forcing is a sum of terms
   `x^k e^(bx) sin(cx)` / `cos(cx)`, including products and sums. Powers of
   sines and cosines are reduced first (`cos^2`, `sin^3`, `sin·cos`), because
   they are products of the eligible family.
   Resonance: the trial form is multiplied by `x^s`, where `s` is the
   multiplicity of the matching characteristic root.
3. **Variation of parameters** when the forcing is not eligible (`tan`, `sec`,
   `ln`, `1/x`, `e^x/x`, ...), or when the equation has variable coefficients
   and a fundamental set is known. The Wronskian/Cramer formulas are used for
   any order.
4. **Non-elementary integrals stay exact.** If `∫ y_i g / W` has no elementary
   antiderivative, the result keeps an `Integral(...)` node and the response has
   `closed_form = false`. It is never approximated and never reported as a
   closed form.
5. **Verification by substitution.** Every solution is substituted back. A
   closed form must have a zero residual; an open integral is checked through
   the two algebraic equations that define `u_i'`, which the
   variation-of-parameters theorem makes equivalent.

## Cost model

Undetermined coefficients is the default when eligible. The deterministic cost
is the number of unknown coefficients in the trial form after the resonance
modification; variation of parameters costs one Wronskian plus `n` integrals.
For the supported families the trial form is always smaller, so the reader does
not switch methods on cost. The exception is a non-elementary integral, where
variation of parameters is the only exact option.

## Response field

`method` carries the name the UI shows:

| Value | Meaning |
|---|---|
| `characteristic_equation` | constant coefficients, homogeneous |
| `undetermined_coefficients` | constant coefficients, eligible forcing |
| `variation_of_parameters` | general forcing or known fundamental set |
| `cauchy_euler` | `x^r` substitution |
| `reduction_of_order` | one solution known, or a missing-variable form |
| `direct_integration` | only the highest derivative appears |
| `separable`, `exact`, `integrating_factor`, `bernoulli`, `homogeneous_substitution`, `riccati`, `clairaut`, `linear_substitution`, `quadrature` | first order |
| `runge_kutta` | the labelled numerical fallback |

`type_id` remains the classification and is unchanged; `method` is additive and
backward compatible.

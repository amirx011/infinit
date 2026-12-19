# Classification quick reference (Persian labels, code order)

Archived 2026-12-19 from `SKILL.md §3.4.1`. A prompt-side summary only: the C++
`firstOrderForms`/dispatch order and `docs/classification_order.md` are the source
of truth. Never let this drift from the code.

Pre-processing: order -> degree -> linear in `y'` -> constant/variable
coefficients -> homogeneous/non-homogeneous. Only then try the families.

First order (first match owns the label):

| # | Family | Persian | Shape |
|---:|---|---|---|
| 1 | separable | جداپذیر | `y' = f(x)·g(y)` |
| 2 | exact | دقیق | `M dx + N dy = 0`, `∂M/∂y = ∂N/∂x` |
| 3 | linear | خطی مرتبه اول | `y' + P(x)y = Q(x)` |
| 4 | Bernoulli | برنولی | `y' + P(x)y = Q(x)y^n` |
| 5 | homogeneous | همگن | `y' = f(y/x)` |
| 6 | integrating factor | عامل انتگرال | `(My−Nx)/N` only in `x`, or `(Nx−My)/M` only in `y` |
| 7 | Riccati | ریکاتی | `y' = q0 + q1y + q2y²` |
| 8 | Clairaut / Lagrange | کلرو / لاگرانژ | `y = xy' + f(y')`, only when not linear in `y'` |
| 9 | affine shift / linear substitution | تبدیل خطی | `y' = f(ax+by+c)` |
| 10 | direct quadrature | انتگرال مستقیم | `y' = f(x)` |

Higher order: `reduction_missing_y` -> direct integration -> `linear_cc`
(homogeneous then non-homogeneous) -> `linear_higher` (Cauchy–Euler and
variable-coefficient canonical) -> `reduction_missing_x` -> numeric
second-order fallback (labelled approximation).

Order notes:

- Separable comes before exact: every separable equation is exact, but the
  separable solution is simpler.
- Bernoulli comes after linear: `n = 0` and `n = 1` are just the linear case.
- The Persian list above is a prompt-side quick reference; the C++
  `firstOrderForms`/dispatch order and `docs/classification_order.md` remain
  the source of truth. Never let the quick reference drift from the code.

# Writing input

infinit reads plain text. Type mathematics the way you would write it on
paper, not LaTeX: `^` is a power, `*` or juxtaposition multiplies, and `pi`,
`e` and `inf` are names the engine already knows.

This guide is written for notebook cells. The notebook accepts this syntax
directly, so the same text works there. The workbench pages are the exception:
each has its own fields (a matrix, a coefficient list, an edge list) and prints
the expected format under the input.

Every table example and definition here is replayed against the engine by
`python/audit/check_input_guide.py`, which the documentation guard runs, so a
change in behaviour fails the build instead of leaving this page wrong.

## 1. Sixty seconds

| Type this | You get |
|---|---|
| `2 + 2` | `4` |
| `1/3 + 1/6` | `1/2` |
| `x^2 - 4 = 0` | `{-2, 2}` |
| `diff(x^3, x)` | `3*x^2` |
| `integral(x^2, x, 0, 1)` | `1/3` |
| `lim(sin(x)/x, x->0)` | `1` |
| `det([[1, 2], [3, 4]])` | `-2` |
| `y' + y/x = x^2` | `1/4*x^3 + C/x` |
| `u_t = u_xx` | `exp(-t)*sin(x)` |
| `binom_pmf(10, 5, 1/2)` | `63/256` |

The rest of this guide explains why each of those lines is read the way it is,
and how to reach the rest of the engine.

## 2. How a cell is read

A cell is classified before anything is evaluated, in this order:

| The cell looks like | It is treated as |
|---|---|
| `a := 3`, `f(x) := x^2` | a definition for the rest of the notebook |
| `ode(...)`, `dsolve(...)`, `pde(...)` | an explicit solver call |
| text containing `y'`, `y''`, `dy/dx`, `d²y/dx²` | a one-variable differential equation |
| text containing `∂`, `u_t`, `u_xx`, or a Leibniz derivative in two variables | a partial differential equation |
| a lone `[[...]]` block, or two or more bracket-free rows | a matrix, answered with its determinant |
| anything else | a general kernel request |

The two rules worth memorising:

- `x^2 - 4` is an expression, so it is only simplified. `x^2 - 4 = 0` is an
  equation, so it is solved.
- A single `=` never defines anything. Definitions use `:=`, so `f(x) = x^2`
  is still an equation to solve.

An equation is solved for `x` when it appears, otherwise for `t`, then `z`,
then `y`, so `t^2 - 1 = 0` solves for `t`. Name the variable when it could be
ambiguous or when it is outside that list: `solve(t^2 - 1 = 0, t)`. An equation
the solver cannot invert comes back rearranged with a diagnostic instead of a
root set; `y = x^2` returns `y - x^2`.

## 3. Numbers and operators

| Type this | You get |
|---|---|
| `2/4 + 1/6` | `2/3` |
| `0.25 + 1/4` | `1/2` |
| `2^10` | `1024` |
| `2^3^2` | `512` (powers are right-associative) |
| `5!` | `120` |
| `sqrt(8)` | `2*sqrt(2)` |
| `abs(-3)` | `3` |
| `evalf(pi)` | `3.141592654` |

Every number stays exact. A decimal such as `0.25` becomes the fraction `1/4`
instead of a floating-point value. A result only turns into a decimal when you
ask for one with `evalf(...)`, or when the requested answer is numeric by
nature, as with a distribution function.

The usual Unicode symbols are accepted and normalised: `−` as minus, `×` as
multiply, `÷` as divide, `π` as `pi`, and Persian or Arabic digits such as
`۲ + ۳`. A decimal comma is not a decimal point: write `2.5`, not `2,5`.

Exact integers are signed 64-bit. A power that leaves that range is refused
rather than rounded, so `2^62` is exact and `2^63` reports `power too large`
where `2^10` is fine. Reduce the exponent, or work with the logarithm of the
quantity instead.

### Multiplication without a sign

Juxtaposition multiplies: `2x`, `3(x+1)`, `(x+1)(x-1)`, `2xy` and `2XY` all
work, and function names, constants such as `pi` and differentials such as
`dx` are never split.

The one trap is a name that starts with a letter and ends with a digit:
`x2` is a variable called `x2`, not `x*2`. Write the multiplication sign, or
put the number first.

## 4. Functions

| Group | Names |
|---|---|
| Trigonometric | `sin`, `cos`, `tan`, `cot`, `sec`, `csc` |
| Inverse trigonometric | `asin`, `acos`, `atan` |
| Hyperbolic | `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh` |
| Exponential and logarithmic | `exp`, `ln`, `log`, `e^x` |
| Other | `sqrt`, `abs` |

`log` is the natural logarithm, exactly like `ln`. Function names are not
case-sensitive (`Sin(pi/2)` is `1`), and a power applies to the call:
`sin^2(x)` and `sin(x)^2` are the same expression.

An unknown name is an error, not a silent new function: `gamma(x)` reports an
unknown function.

## 5. Equations and inequalities

| Type this | You get |
|---|---|
| `x^2 - 4 = 0` | `{-2, 2}` |
| `x^3 - x = 0` | `{-1, 0, 1}` |
| `x^4 - 1 = 0` | `{-1, 1}` |
| `solve(exp(x) = 2, x)` | `{ln(2)}` |
| `x^2 + 1 = 0` | `∅` (no real solution) |
| `sin(x) = 1/2` | `1/6*pi + 2*pi*k or 5/6*pi + 2*pi*k` |
| `x^2 - 1 > 0` | `(-inf, -1) ∪ (1, inf)` |
| `solve_system([x+y = 3, x-y = 1], [x, y])` | `x=2, y=1` |

Solutions are real, so the complex roots of `x^4 - 1 = 0` are not part of the
answer. A trigonometric equation returns an image set, written with the
integer `k`.

Systems are linear. A nonlinear system is reported with a diagnostic instead
of being solved approximately, so `solve_system([x^2+y^2 = 5, x+y = 3], [x, y])`
does not produce a solution.

## 6. Calculus

| Type this | You get |
|---|---|
| `diff(x^3*sin(x), x)` | `x^2*(3*sin(x) + x*cos(x))` |
| `diff(x^4, x, 2)` | `12*x^2` |
| `d/dx(x^2)` | `2*x` |
| `integral(x^2, x)` | `1/3*x^3` |
| `integral(x^2, x, 0, 1)` | `1/3` |
| `integral(1/x, x)` | `ln(abs(x))` |
| `integral(exp(-x^2), x, -inf, inf)` | `sqrt(pi)` |
| `lim(sin(x)/x, x->0)` | `1` |
| `lim((1 + 1/x)^x, x->inf)` | `e` |
| `lim(1/x, x->0+)` | `inf` |
| `sum(1/n^2, n=1, inf)` | `1/6*pi^2` |
| `sum(n, n=1, 100)` | `5050` |
| `product(k, k=1, 5)` | `120` |
| `series(exp(x), x, 0, 4)` | `x + 1/24*x^4 + 1/6*x^3 + 1/2*x^2 + 1` |
| `taylor(sin(x), x, 0, 5)` | `x - 1/6*x^3 + 1/120*x^5` |
| `subs(x^2 + 1, x=3)` | `10` |

The variable and the bounds are separate arguments, separated by commas:
`integral(expr, x, a, b)`. Two textbook spellings also work:
`integral(x^2) dx` and `integral(x^2) dx from 0 to 1`. Subscript bounds such as
`∫_0^1` do not, because `_0` is read as part of a name.

Limits use `->`: `x->0`, `x->inf`, `x->-inf`, and one-sided forms such as
`x->0+` and `x->0-`. When a limit does not exist, the engine keeps the
expression and attaches a diagnostic: `lim(sin(x), x->inf)` returns `sin(x)`
with `dne.oscillating` instead of printing a number.

When no closed form exists the engine says so and leaves the work visible:
`integral(sin(x^2), x)` returns `Integral(sin(x^2), x)` with
`closed_form = false`.

`subs` takes an equation as its second argument, `subs(expr, x=3)`, not a
third positional value.

## 7. Differential equations

Any of these forms is a differential equation:

| Type this | You get |
|---|---|
| `y' = y` | `ln(abs(y)) - x` |
| `y' + y/x = x^2` | `1/4*x^3 + C/x` |
| `y' = y^2, y(0) = 1` | `-1/(x - 1)` |
| `y'' + y = 0` | `C*cos(x) + C2*sin(x)` |
| `y'' + y = 0, y(0) = 0, y'(0) = 1` | `sin(x)` |
| `y'' - 3y' + 2y = exp(x)` | `C2*exp(2*x) + exp(x)*(C - x)` |
| `x^2*y'' + x*y' + y = 0` | `C*cos(ln(x)) + C2*sin(ln(x))` |
| `ode((2y - 3x)dx + x dy = 0)` | `x + C/x^2` |
| `dsolve(y' = x*y)` | `-x^2 + 2*ln(abs(y))` |

Rules:

- Initial conditions follow the equation after a comma: `y' = y^2, y(0) = 1`.
  For a second-order equation give both, `y(0)` and `y'(0)`.
- `C`, `C2`, `C3` and so on are the integration constants.
- The app names the family it found (separable, linear, Bernoulli, exact,
  homogeneous, Cauchy-Euler, constant coefficients, order reduction) and shows
  the derivation.
- When `y` cannot be isolated the cell prints the implicit relation. `y' = y`
  gives `ln(abs(y)) - x`; the equivalent explicit form is `y = C*e^x`, but the
  cell shows the relation the solver returned.
- A second-order equation that no exact family covers falls back to a labelled
  numerical solution, marked `numeric`.
- A first-order equation outside every exact family is refused with a stable
  error instead of guessed: `y' = sin(x*y)` reports `ode.f16`.

`dsolve(...)` and `ode(...)` force the differential-equation path even when the
text does not contain a prime, which is useful for a written-out form:
`dsolve(y' = x*y)`. A differential written only with differentials, such as
`(2y - 3x)dx + x dy = 0`, needs that wrapper because the cell detector looks
for a prime.

### Partial differential equations

Partial derivatives can be written as subscripts, with the partial sign, or in
Leibniz form:

| Type this | You get |
|---|---|
| `u_t = u_xx` | `exp(-t)*sin(x)` |
| `u_t = 4*u_xx, u(x,0)=sin(2*x), u(0,t)=u(pi,t)=0` | `exp(-16*t)*sin(2*x)` |
| `u_tt = 4*u_xx, u(x,0)=sin(3*x), u_t(x,0)=0, u(0,t)=u(L,t)=0` | `cos(6*t)*sin(3*x)` |
| `u_xx + u_yy = 0, u(0,y)=0, u(pi,y)=0, u(x,0)=0, u(x,pi)=sin(x)` | `sin(x)*sinh(y)/sinh(pi)` |
| `u_t + 2*u_x = 0, u(x,0)=sin(x)` | `sin(-2*t + x)` |

`u_t`, `u_{xx}` and `∂²u/∂x²` are the same kind of input. Conditions are
separated by commas: `u(x,0)=sin(x)`, `u(0,t)=u(L,t)=0`, `u_t(x,0)=0`. The
engine recognises the heat, wave and Laplace problems, and first-order
transport. Without conditions it returns the standard solution for the family,
for example `u_t = u_xx` gives `exp(-t)*sin(x)`.

## 8. Matrices and linear algebra

Rows sit in brackets, entries are separated by commas, and whitespace is
free: `[[1, 2], [3, 4]]`. Entries may be fractions or symbols, so
`det([[1/2, 1], [1, 1]])` returns `-1/2` and `det([[a, b], [c, d]])` returns
`a*d - b*c`.

| Type this | You get |
|---|---|
| `det([[1, 2], [3, 4]])` | `-2` |
| `inverse([[1, 2], [3, 4]])` | `[[-2, 1], [3/2, -1/2]]` |
| `rank([[1, 2], [2, 4]])` | `1` |
| `rref([[1, 2, 3], [4, 5, 6]])` | `[[1, 0, -1], [0, 1, 2]]` |
| `transpose([[1, 2, 3], [4, 5, 6]])` | `[[1, 4], [2, 5], [3, 6]]` |
| `trace([[1, 2], [3, 4]])` | `5` |
| `eigenvalues([[2, 1], [1, 2]])` | `{1, 3}` |
| `multiply([[1, 2], [3, 4]], [[5, 6], [7, 8]])` | `[[19, 22], [43, 50]]` |
| `matrix_add([[1, 2]], [[3, 4]])` | `[[4, 6]]` |
| `matrix_scale([[1, 2]], 3)` | `[[3, 6]]` |

A lone matrix is answered with its determinant, because that is what the
scanner sends when it reads a matrix off a page:

| Type this | You get |
|---|---|
| `[[1, 2], [3, 4]]` | `det(A) = -2` |

Use the named call when you want something else, and keep it explicit in a
notebook so the next reader is not surprised.

Matrix arithmetic needs a named operation; `[[1, 2], [3, 4]] * 2` is not a
product. A singular matrix is refused with a singular-matrix diagnostic rather
than an inverse full of divisions by zero. The exact matrix path accepts up to
8×8; a larger request is refused with a size diagnostic.

## 9. Discrete mathematics

| Type this | You get |
|---|---|
| `prime_factor(360)` | `2^3 * 3^2 * 5` |
| `gcd(462, 1071)` | `21` |
| `lcm(4, 6)` | `12` |
| `isprime(97)` | `1` |
| `modinv(3, 11)` | `4` |
| `crt(2,3;3,5)` | `8` |
| `comb(10, 3)` | `120` |
| `perm(10, 3)` | `720` |
| `fib(10)` | `55` |
| `lucas(10)` | `123` |
| `euler_phi(36)` | `12` |
| `carmichael(12)` | `2` |
| `catalan(5)` | `42` |
| `bell(4)` | `15` |
| `derangement(4)` | `9` |
| `stirling2(5, 2)` | `15` |
| `partition(5)` | `7` |
| `primitive_root(7)` | `3` |
| `jacobi(2, 15)` | `1` |
| `recurrence(1,1;0,1;10)` | `55` |

Two shapes need a word of explanation. A semicolon splits a list into groups:

- `crt(2,3;3,5)` reads as `x ≡ 2 (mod 3)` and `x ≡ 3 (mod 5)`.
- `recurrence(1,1;0,1;10)` gives the coefficients `a_n = a_{n-1} + a_{n-2}`,
  the starting values `a_0 = 0, a_1 = 1`, and asks for `a_10`.

Relations and graphs take a matrix or an edge list:

| Type this | You get |
|---|---|
| `truth_table(a & b)` | `tautology=false; satisfiable=true; minimal=a & b` |
| `truth_table(a \| !a)` | `tautology=true; satisfiable=true; minimal=1` |
| `relation_analyze(1,1,0;1,1,0;0,0,1)` | `reflexive=true; symmetric=true; transitive=true; equivalence=true; partial order=false; lattice=false` |
| `graph_shortest(4;0-1:1,1-2:2,0-2:5;0;2)` | `distance=3; path=0->1->2` |
| `graph_mst(3;0-1:1,1-2:2,0-2:5)` | `weight=3; edges=0-1,1-2:2` |
| `graph_maxflow(4;0-1:3,0-2:2,1-2:1,1-3:2,2-3:3;0;3)` | `5` |
| `graph_trees(3;0-1,1-2,0-2)` | `3` |

In the graph calls the first field is the vertex count, then the edges as
`u-v:weight`, then the source and the sink where the algorithm needs them. The
logic operators are `!`, `&` and `|`; words such as `and` and `or` are not
accepted by `truth_table`.

## 10. Probability and statistics

Exact answers come first. A binomial mass is a fraction, not a decimal:

| Type this | You get |
|---|---|
| `binom_pmf(10, 5, 1/2)` | `63/256` |
| `binom_cdf(10, 5, 1/2)` | `319/512` |
| `geom_pmf(3, 1/2)` | `1/8` |
| `geom_cdf(3, 1/2)` | `7/8` |
| `hypergeom_pmf(10, 5, 3, 2)` | `5/12` |
| `negbinom_pmf(3, 2, 1/2)` | `1/8` |
| `bayes(1/3,2/3;1/2,1/4)` | `posterior=[1/2, 1/2]` |
| `total_prob(1/3,2/3;1/2,1/4)` | `1/3` |
| `moments(binomial;10,1/2)` | `mean=5; variance=5/2; skewness=0; excess_kurtosis=-0.2` |
| `markov(2;7/10,3/10;2/5,3/5)` | `unique=true; stationary=[4/7, 3/7]` |
| `markov_power(2;7/10,3/10;2/5,3/5;2)` | `P^2=[61/100, 39/100]; [13/25, 12/25]` |
| `mgf_binom(2, 1/2)` | `1/4*(exp(t) + 1)^2` |

A distribution function or a summary of data is a number by nature, so these
are answered in decimals and marked numeric:

| Type this | You get |
|---|---|
| `norm_cdf(1.96)` | `0.975002104852` |
| `norm_quantile(0.975)` | `1.95996398454` |
| `poisson_cdf(3, 2)` | `0.857123460499` |
| `t_cdf(2.228138851986274, 10)` | `0.975` |
| `describe(2,4,4,4,5,5,7,9)` | `mean=5; sd=2.1380899353; var=4.57142857143; median=4.5; iqr=1.5; min=2; max=9; n=8` |
| `pearson(1,2,3,4,5;2,4,6,8,10)` | `1` |
| `linreg(1,2,3,4,5;2,4,6,8,10)` | `intercept=7.94410929039e-16; slope=2; r2=1; se=1.05714376934e-15` |
| `ttest1(1,2,3,4,5;3)` | `statistic=0; p=1; df=4` |
| `ci_mean(1,2,3,4,5;0.95)` | `[1.03675683852, 4.96324316148]` |
| `anova(1,2,3\|4,5,6\|7,8,9)` | `statistic=27; p=0.001; df=2` |
| `chisq_ind(10,20;30,40)` | `statistic=0.793650793651; p=0.372998483613; df=1` |

Paired samples are separated by a semicolon, so `pearson(x;y)` and
`linreg(x;y)` take the two lists. `ci_mean(sample;level)` needs the confidence
level; without it the call is rejected. Groups in `anova` are separated by
`|`, and `chisq_ind` takes the contingency table one row per field.

## 11. Definitions and reuse

A definition stores a name for every cell run after it:

```
a := 3
f(x) := x^2 - 3*x
```

Then `a^2` is `9`, `f(3)` is `0` and `f(a)` is `0` as well. The stored body is
substituted into later cells, and the notebook marks answers that depended on
an edited definition as stale until they run again.

`:=` is the only assignment operator. `f(x) = x^2` is an equation, and a cell
that mentions its own name is refused as recursive.

## 12. Reading the answer

- **Exact by default.** A fraction, a radical, a logarithm or a named constant
  stays in that form. Ask for a decimal with `evalf(...)`, or use an action
  whose answer is numeric by nature.
- **`closed_form = false`** means the engine did not find a closed form. You
  get the unchanged object, such as `Integral(sin(x^2), x)`, plus a note, not a
  rounded number in disguise.
- **`∅`** is an empty solution set: no real solution exists, as with
  `x^2 + 1 = 0`.
- **`C`, `C2`, ...** are the constants of integration, in the order the
  equation needs them.
- **Singular and size diagnostics** replace an answer when it does not exist or
  does not fit, rather than returning something almost right.
- **Diagnostics are stable.** When a cell fails, the reason is a named code
  behind the message, so a support report can say exactly what happened.

## 13. Mistakes that cost the most time

| You typed | What happened | Type this |
|---|---|---|
| `x2` | a variable named `x2` | `2*x` |
| `2,5` | trailing input, because `,` separates arguments | `2.5` |
| `∫_0^1 x^2 dx` | `_0` read as part of a name | `integral(x^2, x, 0, 1)` |
| `DET([[1,2],[3,4]])` | refused, because action names are lower case | `det([[1,2],[3,4]])` |
| `f(x) = x^2` | an equation to solve, not a definition | `f(x) := x^2` |
| `y = x^2` | rearranged as `y - x^2`, because the solver cannot invert it | `f(x) := x^2`, or `y := x^2` |
| `[[1,2],[3,4]] * 2` | matrix arithmetic needs a named call | `matrix_scale([[1,2],[3,4]], 2)` |
| `subs(x^2+1, x, 3)` | the value is not a positional argument | `subs(x^2+1, x=3)` |
| `gamma(x)` | unknown function | a supported name from section 4 |
| `x^4 - 1 = 0` | real roots only, so complex ones are absent | expected behaviour |
| `2^100` | outside the exact range | reduce the exponent |

## 14. Reference

### Alternate spellings

| Canonical | Also accepted |
|---|---|
| `simplify` | `sqrt`, `root` |
| `factor` | `factorize` |
| `partial_fractions` | `apart` |
| `solve` | `roots` |
| `differentiate` | `diff`, `derivative` |
| `integrate` | `integral`, `int` |
| `limit` | `lim` |
| `taylor` | `maclaurin` |
| `matrix` | `det`, `inverse`, `rank`, `transpose`, `multiply`, `product_matrix` |
| `matrix_add` | `add_matrices` |
| `matrix_subtract` | `subtract_matrices` |
| `matrix_scale` | `scale_matrix`, `matrix_scalar` |
| `hermitian_transpose` | `conj_transpose` |
| `ode` | `dsolve` |
| `prime_factor` | `factor_integer` |

### Actions by area

| Area | Names |
|---|---|
| Algebra | `simplify`, `expand`, `factor`, `partial_fractions` |
| Equations | `solve`, `inequality`, `solve_system` |
| Calculus | `differentiate`, `integrate`, `limit`, `sum`, `series`, `product`, `taylor`, `subs`, `evalf` |
| Linear algebra | `matrix`, `rref`, `trace`, `eigenvalues`, `matrix_add`, `matrix_subtract`, `matrix_scale`, `hermitian_transpose`, `is_hermitian`, `is_unitary`, `complex_qr`, `complex_cholesky`, `hermitian_eigen`, `schur`, `polar`, `qz`, `generalized_eigen`, `jordan`, `ldlt`, `sparse_preconditioned_solve`, `lanczos`, `arnoldi`, `randomized_svd`, `tikhonov`, `tsvd`, `sylvester`, `riccati`, `matrix_sqrt`, `matrix_log` |
| Differential equations | `ode`, `pde` |
| Number theory | `prime_factor`, `isprime`, `gcd`, `lcm`, `modinv`, `crt`, `jacobi`, `primitive_root` |
| Combinatorics | `comb`, `perm`, `stirling1`, `stirling2`, `derangement`, `bell`, `catalan`, `partition`, `fib`, `lucas`, `euler_phi`, `carmichael`, `recurrence`, `berlekamp_massey` |
| Logic and graphs | `truth_table`, `relation_analyze`, `graph_shortest`, `graph_mst`, `graph_maxflow`, `graph_trees`, `graph_scc`, `graph_bridges`, `graph_bipartite`, `graph_chromatic`, `graph_bellman_ford` |
| Probability | `bayes`, `total_prob`, `binom_pmf`, `binom_cdf`, `geom_pmf`, `geom_cdf`, `negbinom_pmf`, `hypergeom_pmf`, `poisson_pmf`, `poisson_cdf`, `norm_pdf`, `norm_cdf`, `norm_quantile`, `gamma_cdf`, `beta_cdf`, `chi2_cdf`, `t_cdf`, `f_cdf`, `exp_cdf`, `weibull_cdf`, `lognormal_cdf` |
| Probability, continued | `markov`, `markov_power`, `mgf_binom`, `mgf_pmf`, `moments` |
| Statistics | `describe`, `pearson`, `spearman`, `linreg`, `multireg`, `ztest`, `ttest1`, `ttest2`, `chisq_gof`, `chisq_ind`, `anova`, `ci_mean` |
| Other | `jacobian_det` |

### Quotas

| What | Limit |
|---|---|
| Exact matrix path (determinant, inverse, elimination) | 8×8 |
| Advanced complex matrix input (QR, Cholesky, Schur, QZ, Jordan, matrix functions) | 80×80 |
| Real dense preconditioning input | 200×200 |
| Sparse solve input | 20,000 rows/columns and 400,000 nonzeros |
| Exact integers | signed 64-bit; `2^62` is exact, `2^63` is refused |
| Derivative order | 10 |

## 15. Outside the notebook

The notebook follows the same syntax, so everything above applies there
unchanged. The other entries behave differently:

- A workbench page asks for one thing at a time, with its own fields. It shows
  the format it wants under the input (`1, 2, 3` for a coefficient list, the
  matrix editor for a matrix, `0-1:3, 1-2:2` for an edge list).
- A scanned formula is written into a cell as text, so it is editable and
  re-runnable like anything typed by hand.

For the engine contract behind all of this, see
[`api.md`](api.md); the notebook's execution model is in
[`notebook-architecture.md`](notebook-architecture.md), and the terse grammar
reference for developers is [`expressions.md`](expressions.md).

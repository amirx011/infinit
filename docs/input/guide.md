# Writing input
infinit reads plain text the way you write mathematics: `^` is a power, `*` or juxtaposition multiplies, and `pi`, `e` and `inf` are built-in names. This guide uses notebook-cell syntax; workbench pages have their own fields and show the expected format under the input. Every table example and section 11 example is replayed against the engine by `python/audit/check_input_guide.py`, so a behaviour change fails the build instead of leaving this page wrong.
## 1. Sixty seconds

| Type this | You get |
|---|---|
| `2 + 2` | `4` |
| `1/3 + 1/6` | `1/2` |
| `x^2 - 4 = 0` | `{-2, 2}` |
| `diff(x^3, x)` | `3*x^2` |
| `integral(x^2, x, 0, 1)` | `1/3` |
| `y' + y/x = x^2` | `1/4*x^3 + C/x` |
| `binom_pmf(10, 5, 1/2)` | `63/256` |
## 2. How a cell is read
A cell is classified in order: `a := 3` / `f(x) := x^2` is a definition; `ode(...)`, `dsolve(...)`, `pde(...)` is an explicit solver call; text with `y'`, `y''`, `dy/dx`, `d²y/dx²` enters the ODE solver; text with `∂`, `u_t`, `u_xx` or a two-variable Leibniz derivative enters the PDE solver; a lone `[[...]]` block (or two or more bracket-free rows) is a matrix answered by its determinant; anything else goes to the general kernel. `x^2 - 4` is simplified as an expression, while `x^2 - 4 = 0` is solved; a single `=` never defines anything (definitions use `:=`), so `f(x) = x^2` is still an equation. Equations solve for `x`, otherwise `t`, then `z`, then `y`; name the variable when ambiguous with `solve(t^2 - 1 = 0, t)`. An equation the solver cannot invert returns rearranged with a diagnostic, e.g. `y = x^2` gives `y - x^2`. Section 11 definitions store names for every later cell; editing a definition marks dependent answers stale until re-run, and a cell mentioning its own name is refused as recursive.
## 3. Numbers and operators

| Type this | You get |
|---|---|
| `2/4 + 1/6` | `2/3` |
| `0.25 + 1/4` | `1/2` |
| `2^3^2` | `512` |
| `sqrt(8)` | `2*sqrt(2)` |
Operators: `+ - * / ^ **`, parentheses `() [] {}`, absolute value `|...|`; power is right-associative (`2^3^2 = 512`). Decimal input becomes an exact fraction, exact integers are signed 64-bit (`2^62` is exact, `2^63` refused), and no automatic `double` conversion occurs. `e` and `pi` are symbolic constants; `log` is natural logarithm.
## 4. Functions
`sin`, `cos`, `tan`, `cot`, `sec`, `csc`, `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh`, `exp`, `ln`, `log`, `sqrt`, `abs` (case-insensitive; `SIN(x)` = `sin(x)`). `xy` and `2XY` multiply short variable runs; function names, constants and differentials (`dx`, `dy`) are not split.
## 5. Equations and inequalities

| Type this | You get |
|---|---|
| `x^2 - 4 = 0` | `{-2, 2}` |
| `solve(exp(x) = 2, x)` | `{ln(2)}` |
| `x^2 + 1 = 0` | `∅` |
| `solve_system([x+y = 3, x-y = 1], [x, y])` | `x=2, y=1` |
Inequalities use `<`, `<=`, `>`, `>=` and return interval union notation. Real roots are returned by default; complex roots are omitted unless requested by the appropriate complex action. `∅` means no real solution, and trigonometric families use `pi*k` symbols.
## 6. Calculus

| Type this | You get |
|---|---|
| `diff(x^3*sin(x), x)` | `x^2*(3*sin(x) + x*cos(x))` |
| `diff(x^4, x, 2)` | `12*x^2` |
| `integral(1/x, x)` | `ln(abs(x))` |
| `integral(exp(-x^2), x, -inf, inf)` | `sqrt(pi)` |
| `lim((1 + 1/x)^x, x->inf)` | `e` |
| `taylor(sin(x), x, 0, 5)` | `x - 1/6*x^3 + 1/120*x^5` |
Derivatives support `d/dx(...)` and order up to 10. Integrals use tables, substitution, parts, rational functions or trigonometric forms; an elementary antiderivative stays an exact `Integral(...)` node with `closed_form = false` when no closed form is found. Limits detect one-sided, infinite and oscillating behaviour; series/products and definite integrals stay exact where possible.
## 7. Differential equations

| Type this | You get |
|---|---|
| `y' + y/x = x^2` | `1/4*x^3 + C/x` |
| `y'' + y = 0, y(0) = 0, y'(0) = 1` | `sin(x)` |
| `y'' - 3y' + 2y = exp(x)` | `C2*exp(2*x) + exp(x)*(C - x)` |
| `x^2*y'' + x*y' + y = 0` | `C*cos(ln(x)) + C2*sin(ln(x))` |
`dsolve(...)` and `ode(...)` force the ODE solver; primes, Leibniz notation and differential forms are recognized directly. First-order families include separable, exact, linear, Bernoulli, homogeneous, integrating factor, Riccati, Clairaut, Lagrange and linear substitutions; higher orders handle constant coefficients, direct integration, missing `x`/`y` and Cauchy–Euler. Only non-linear second-order equations offer a labelled RK4 numeric path (`numeric_only = true`); unsupported forms fail with stable `ode.f*` codes.
### Partial differential equations

| Type this | You get |
|---|---|
| `u_t = u_xx` | `exp(-t)*sin(x)` |
| `u_tt = 4*u_xx, u(x,0)=sin(3*x), u_t(x,0)=0, u(0,t)=u(L,t)=0` | `cos(6*t)*sin(3*x)` |
| `u_t + 2*u_x = 0, u(x,0)=sin(x)` | `sin(-2*t + x)` |
`pde(...)` forces the PDE solver; subscripts and Leibniz derivatives are recognized. Heat, wave, Laplace, separation of variables, characteristics and finite-difference workbenches cover transport, polar/annular/membrane/spherical domains and systems.
## 8. Matrices and linear algebra

| Type this | You get |
|---|---|
| `det([[1, 2], [3, 4]])` | `-2` |
| `inverse([[1, 2], [3, 4]])` | `[[-2, 1], [3/2, -1/2]]` |
| `rank([[1, 2], [2, 4]])` | `1` |
| `eigenvalues([[2, 1], [1, 2]])` | `{1, 3}` |
Matrices use `[[a, b], [c, d]]` rows; `transpose`, `trace`, `multiply`, `matrix_add`, `matrix_subtract` and `matrix_scale` work by named call (never bare `[[...]] * 2`). `rref`, determinant, inverse and elimination handle exact matrices up to 8×8; numerical, sparse, optimization, game-theory and advanced complex/Hermitian workbenches are available through actions and topic workbenches.
## 9. Discrete mathematics

| Type this | You get |
|---|---|
| `prime_factor(360)` | `2^3 * 3^2 * 5` |
| `gcd(462, 1071)` | `21` |
| `modinv(3, 11)` | `4` |
| `crt(2,3;3,5)` | `8` |
| `comb(10, 3)` | `120` |
| `fib(10)` | `55` |
| `euler_phi(36)` | `12` |
| `recurrence(1,1;0,1;10)` | `55` |
| `truth_table(a \| !a)` | `tautology=true; satisfiable=true; minimal=1` |
Other actions cover permutations, Stirling/Bell/Catalan/partition numbers, Lucas numbers, Carmichael, primitive roots, Jacobi symbols, Berlekamp–Massey, truth tables, relations, graph MST/max-flow/trees/SCC/bridges/bipartiteness/chromatic number/Bellman–Ford. Semicolons separate argument groups and edge rows; comma-separated `from-to:weight` lists define weighted edges.
## 10. Probability and statistics

| Type this | You get |
|---|---|
| `binom_pmf(10, 5, 1/2)` | `63/256` |
| `bayes(1/3,2/3;1/2,1/4)` | `posterior=[1/2, 1/2]` |
| `moments(binomial;10,1/2)` | `mean=5; variance=5/2; skewness=0; excess_kurtosis=-0.2` |
| `markov(2;7/10,3/10;2/5,3/5)` | `unique=true; stationary=[4/7, 3/7]` |
| `norm_cdf(1.96)` | `0.975002104852` |
| `describe(2,4,4,4,5,5,7,9)` | `mean=5; sd=2.1380899353; var=4.57142857143; median=4.5; iqr=1.5; min=2; max=9; n=8` |
| `linreg(1,2,3,4,5;2,4,6,8,10)` | `intercept=7.94410929039e-16; slope=2; r2=1; se=1.05714376934e-15` |
| `ttest1(1,2,3,4,5;3)` | `statistic=0; p=1; df=4` |
| `anova(1,2,3\|4,5,6\|7,8,9)` | `statistic=27; p=0.001; df=2` |
Probability actions include `total_prob`, binomial/geometric/negative-binomial/hypergeometric/Poisson PMFs and CDFs, `norm_pdf/quantile`, `gamma_cdf`, `beta_cdf`, `chi2_cdf`, `t_cdf`, `f_cdf`, `exp_cdf`, `weibull_cdf`, `lognormal_cdf`, `markov_power`, `mgf_binom`, `mgf_pmf`; statistics include `pearson`, `spearman`, `multireg`, `ztest`, `ttest2`, `chisq_gof`, `chisq_ind` and `anova`.
## 11. Definitions and reuse

```
a := 3
f(x) := x^2 - 3*x
```
Then `a` is `3`, `f(3)` is `0`, `f(a)` is `0`, `f(1)` is `-2`, `f(4)` is `4`, `a+1` is `4`, `a^2` is `9`, `a^3` is `27`, `sqrt(a^2)` is `3`, `f(a)+a` is `3`, `f(-1)` is `4`, `abs(-3)` is `3`, `2^10` is `1024`, `5!` is `120`, `subs(x^2+1, x=3)` is `10`.
Also `taylor(sin(x), x, 0, 5)` is `x - 1/6*x^3 + 1/120*x^5`, `sum(1/n^2, n=1, inf)` is `1/6*pi^2`, `product(k, k=1, 5)` is `120`, `series(exp(x), x, 0, 4)` is `x + 1/24*x^4 + 1/6*x^3 + 1/2*x^2 + 1`, `sin(x) = 1/2` is `1/6*pi + 2*pi*k or 5/6*pi + 2*pi*k`, `x^2 - 1 > 0` is `(-inf, -1) ∪ (1, inf)`, `lim(sin(x)/x, x->0)` is `1`, `integral(x^2, x, 0, 1)` is `1/3`, `det([[1, 2], [3, 4]])` is `-2`, `eigenvalues([[2, 1], [1, 2]])` is `{1, 3}`, `graph_shortest(4;0-1:1,1-2:2,0-2:5;0;2)` is `distance=3; path=0->1->2`, `relation_analyze(1,1,0;1,1,0;0,0,1)` is `reflexive=true; symmetric=true; transitive=true; equivalence=true; partial order=false; lattice=false`, `binom_cdf(10, 5, 1/2)` is `319/512`, `total_prob(1/3,2/3;1/2,1/4)` is `1/3`, `markov_power(2;7/10,3/10;2/5,3/5;2)` is `P^2=[61/100, 39/100]; [13/25, 12/25]`.
Definitions apply to all later cells; the stored body is substituted into later cells, and answers that depended on an edited definition are marked stale until they run again. `:=` is the only assignment operator; a cell that mentions its own name is refused as recursive.
## 12. Reading the answer
- **Exact by default.** Fractions, radicals, logarithms and constants stay exact; ask for a decimal with `evalf(...)` or use an action whose answer is numeric by nature. `closed_form = false` returns the unchanged object (e.g. `Integral(sin(x^2), x)`) plus a note, never a rounded disguise.
- **Symbols and diagnostics.** `∅` is the empty solution set; `C`, `C2`, ... are integration constants in order; singular/size diagnostics replace answers that do not exist or do not fit. Diagnostics use stable named codes behind the message.
## 13. Mistakes that cost the most time
`x2` is a variable named `x2` (write `2*x`); `2,5` is trailing input (write `2.5`); `∫_0^1 x^2 dx` is unsupported (write `integral(x^2, x, 0, 1)`); action names are lower case; `f(x) = x^2` is an equation, not a definition; `[[1,2],[3,4]] * 2` needs `matrix_scale(...)`; `subs(x^2+1, x, 3)` must be `subs(x^2+1, x=3)`; `gamma(x)` is unknown; `x^4 - 1 = 0` returns real roots only; `2^100` exceeds exact range.
## 14. Reference
**Alternate spellings:** `simplify` (`sqrt`, `root`), `factor` (`factorize`), `partial_fractions` (`apart`), `solve` (`roots`), `differentiate` (`diff`, `derivative`), `integrate` (`integral`, `int`), `limit` (`lim`), `taylor` (`maclaurin`), `matrix` (`det`, `inverse`, `rank`, `transpose`, `multiply`, `product_matrix`), `matrix_add` (`add_matrices`), `matrix_subtract` (`subtract_matrices`), `matrix_scale` (`scale_matrix`, `matrix_scalar`), `hermitian_transpose` (`conj_transpose`), `ode` (`dsolve`), `prime_factor` (`factor_integer`).
**Actions by area:** algebra `simplify`, `expand`, `factor`, `partial_fractions`; equations `solve`, `inequality`, `solve_system`; calculus `differentiate`, `integrate`, `limit`, `sum`, `series`, `product`, `taylor`, `subs`, `evalf`; linear algebra `matrix`, `rref`, `trace`, `eigenvalues`, `matrix_add`, `matrix_subtract`, `matrix_scale`, `hermitian_transpose`, `is_hermitian`, `is_unitary`, `complex_qr`, `complex_cholesky`, `hermitian_eigen`, `schur`, `polar`, `qz`, `generalized_eigen`, `jordan`, `ldlt`, `sparse_preconditioned_solve`, `lanczos`, `arnoldi`, `randomized_svd`, `tikhonov`, `tsvd`, `sylvester`, `riccati`, `matrix_sqrt`, `matrix_log`; ODE/PDE `ode`, `pde`; number theory `prime_factor`, `isprime`, `gcd`, `lcm`, `modinv`, `crt`, `jacobi`, `primitive_root`; combinatorics `comb`, `perm`, `stirling1`, `stirling2`, `derangement`, `bell`, `catalan`, `partition`, `fib`, `lucas`, `euler_phi`, `carmichael`, `recurrence`, `berlekamp_massey`; logic/graphs `truth_table`, `relation_analyze`, `graph_shortest`, `graph_mst`, `graph_maxflow`, `graph_trees`, `graph_scc`, `graph_bridges`, `graph_bipartite`, `graph_chromatic`, `graph_bellman_ford`; probability/statistics as listed in section 10; other `jacobian_det`.
**Quotas:** exact matrix path 8×8; advanced complex matrix input 80×80; real dense preconditioning input 200×200; sparse solve 20,000 rows/columns and 400,000 nonzeros; exact integers signed 64-bit; derivative order 10.
## 15. Outside the notebook
Workbench pages ask for one thing at a time with their own fields and show the expected format (`1, 2, 3` for a coefficient list, the matrix editor for a matrix, `0-1:3, 1-2:2` for an edge list). A scanned formula is written into a cell as editable text and re-runs like typed input. See [`engine/api.md`](../engine/api.md) for the engine contract, [`notebook/architecture.md`](../notebook/architecture.md) for execution semantics, and [`engine/expressions.md`](../engine/expressions.md) for the terse grammar reference.

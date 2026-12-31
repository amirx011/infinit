# infinit API reference

Core version: **1.0.0**. The JSON contract and C ABI are shared by the UI, tests and external tools; the executable contract reference is `python/audit/contract.py` and the header is `core/include/odecore.h`.

## 1. C ABI

```c
#include "odecore.h"
char* ode_solve(const char* request_json);
void ode_free(char* text);
const char* ode_core_version(void);
```

- `ode_solve` takes a JSON request and returns a fresh `malloc` string; even failures return JSON with `ok=false`, and only out-of-memory returns `NULL`. `ode_free` releases it and `ode_core_version` returns the fixed version string (`"1.0.0"`). Input/output are UTF-8 and calls are independent with no global state.
- The calculator has a separate ABI available from the same `libodecore`: `calc_kernel_eval_json(request_json)`, `calc_kernel_free_string(text)` and `calc_kernel_version()` (header `calc_kernel/c_api.h`).

## 2. Request modes

| `mode` | Main input and output |
|---|---|
| `general` | Free-form expression, equation, integral, limit, sum, matrix or factorisation; always exact or `closed_form=false` with `error_code="no_closed_form"`. Sets appear in `solution.latex`; matrices use `type_id="matrix"` and shape `[[a,b],[c,d]]`. |
| `ode` (default) | `input` equation, `x`/`y`, optional `particular` for Riccati, and `lang`. |
| `wronskian` | `functions` (array or string, up to 6 functions) and `x`. |
| `envelope` / `orthogonal` / `oblique` | `input`, `c`, `x`, `y`; `orthogonal` with a flag or mode; `oblique` with `angle` in degrees between 0 and 90 (`tan α=(m_t−m)/(1+m_t m)`; 90° reduces to the vertical case). Output is `envelope` or `trajectory*` (`trajectory_explicit`, `trajectory_slope`, `trajectory_angle`, `trajectory_mode`). |
| `integral` | `input`, `x`/`vars`, `dimension`, `definite`, `lower`/`upper`. Method in `method` (`table`, `substitution`, `parts`, `rational`, `trig`, `expand`, `sum`, `constant`). Without an elementary antiderivative, returns the `Integral(...)` node with `closed_form=false`; `checks` compares the derivative. |
| `limit` / `continuity` | `input`, `x`, `point`, `side` (`both`/`left`/`right`). |
| `derivative` | `input`, `x`, `order` (default 1; maximum 10). `type_id="derivative"`. |
| `taylor` / `series` | `input`, `x`, `a`, `order` for Taylor/series expansions. |
| `partial` / `integral_apps` | Partial derivative/gradient/Laplacian/directional derivative; integral applications use `kind`, `g`, `a`, `b`, `axis`. |
| `behaviour` / `optimize` | `input`, `x`, `xmin`, `xmax`. Behaviour: `derivative`, `second_derivative`, `critical`, `inflections`, `pieces`. Optimisation: `candidates`, `maximum`/`minimum` and their locations. |
| `tangent` | `input`, `x`, `at`; outputs `tangent`, `normal`, `tangent_slope` and `normal_slope` (for a horizontal tangent, `normal_slope` is null/vertical). |
| `related_rates` | `input`, `var`, `rate_var`, `t`, `q_value`, `w_value`, `given_rate`; `numeric_value` is also returned when complete. |
| `mvt` / `cauchy` / `lhopital` | `input`, plus `g`, `x`, `a`, `b` or `point` where needed. MVT: `checks`, `slope`, `points`, `point_values`, `rolle_applies`; Cauchy checks the ratio `f′(c)/g′(c)`; L'Hôpital checks the fraction's indeterminacy. |
| `field` and graphs | `field`: `input`, `x`, `y`, `xmin/xmax/ymin/ymax`, `cols/rows` (limited to 4–61), `curves`; outputs `rhs`/`rhs_latex`, matrix `slopes` (`number|null`) and each curve with `ic_x`, `ic_y`, `xs`, `ys`. Graph modes: `sample`, `domain`, `field`, `ode_trajectory`, `surface`, `implicit_3d`, `curve_3d`, `param_surface_3d`, `geom_scene_2d`. |
| `format` / `parse` / `latex` | `format` renders text as display LaTeX without parsing/simplifying (`latex`; error `invalid_expression`); `parse` returns canonical form and `interpretedAs`; `latex` converts LaTeX to project syntax (`bad_latex`/`unsupported`). |
| `pde` | `input` with subscripts/Leibniz notation and conditions separated by commas/semicolons; classifies heat, wave, Laplace, separation of variables, first/second order and returns stable errors such as `unsupported_form`, `degenerate_characteristics`, `bad_principal_part`, `bad_length`, `bad_sides`, `bad_profile`, `bad_environment`. |
| `topic` | `{"mode":"topic","topic":"<id>",...}`; parameters are top-level JSON values (number or string). The UI never sends empty fields; an empty string sent directly to the API for list-shaped fields gives `bad_arguments`/`geom_bad_data`. |
| `lang` | Language of raw step/error text: `fa` Persian, any other value English. The UI uses `title_key`/`note_key` for all six locales `en/fa/de/es/fr/ru` and never depends on raw text. |

Request examples (all run through `ode_solve`; default `lang` is `en`):

```json
{"mode":"general","input":"integral(x^2, x, 0, 1)","x":"x","lang":"fa"}
```
```json
{"mode":"ode","input":"y' = y","x":"x","y":"y","particular":"","lang":"en"}
```
```json
{"mode":"wronskian","functions":["sin(x)","cos(x)"],"x":"x"}
```
```json
{"mode":"envelope","input":"y = c*x + c^2","c":"c","orthogonal":false,"x":"x","y":"y"}
```
```json
{"mode":"oblique","input":"y = c*x","c":"c","angle":45,"x":"x","y":"y","lang":"fa"}
```
```json
{"mode":"integral","input":"2*x*cos(x^2)","x":"x","lang":"en"}
```
```json
{"mode":"derivative","input":"x^3*sin(x)","x":"x","order":1}
```
```json
{"mode":"field","input":"(x+y)dx + (x+2y)dy = 0","x":"x","y":"y","xmin":-6,"xmax":6,"ymin":-6,"ymax":6,"cols":17,"rows":17,"curves":6}
```

## 3. Response

A success response usually includes `ok`, `mode`, `type_id` (English type identifier; the UI builds its label from its catalogue), `type_fa`/`type_en` (deprecated and effectively empty), `also_forms` (all matching first-order families in catalogue order), `method`, `variable`, `order`, `engine`, `closed_form`, `error_code`, `solution`, `normalized`, `explicit_y`/`is_explicit`, `param_x`/`param_y`/`param_name`, `singular`, `wronskian`/`independent`, `envelope`, `orthogonal`/`orthogonal_explicit`, `trajectory*`, `steps`, `checks`, `warnings` and `assumptions`. Integral/limit/series and `topic` responses add their own fields.

- **`ExView`:** every expression has three forms: `plain` (ASCII for re-parsing/tests), `pretty` (Unicode fractions, powers, `∫`, `√`) and `latex`; `null` when absent.
- **`Step`:** `title`/`note` are raw text in the requested language and are empty in new responses; `title_key`/`note_key` are translated from the UI catalogue, `params` supplies placeholders and `math` may be `null`.
- **`Check`:** `ok`, `name_key`/`detail_key` and optional `detail_math`; like `Step`, raw text is empty and the UI translates the keys.
- **`field`:** the response is only the sampled grid (`rhs`, `xmin/xmax/ymin/ymax`, `cols/rows`, `slopes` and `curves`), with no solution envelope.

## 4. Errors

```json
{"ok":false,"mode":"ode","error":"","error_code":"ode.f13","error_params":{},"error_detail":"","error_point":null,"steps":[],"checks":[],"warnings":[],"assumptions":[]}
```

`error_code` is stable and the UI translates key `error.<code>`; `error_params` supplies placeholders (such as `{"p0":"x"}`), `error_detail` is for technical diagnostics only, `error_point` is a character position when the parser reports one, and `error` is optional raw text. Common codes: `invalid_expression`, `bad_request`, `bad_latex`, `ode.f13` (no explicit derivative/differential), `ode.f9` (uncovered inhomogeneous case), `ode.f14` (unsupported higher order/form), `ode.f16` (unknown first-order family), `ode.f17` (large coefficients), `unknown_function`, `no_closed_form`. The complete list is in `app/assets/i18n/en.json` under `error.*` keys (309 keys); `fa.json` has all of them, and gaps in the four other catalogues are recorded in `docs/i18n/gaps.md`.

## 5. Calling from Python and Dart

```python
import ctypes, json
lib = ctypes.CDLL("core/build/lib/libodecore.so")
lib.ode_solve.argtypes = [ctypes.c_char_p]
lib.ode_solve.restype = ctypes.c_void_p
lib.ode_free.argtypes = [ctypes.c_void_p]
ptr = lib.ode_solve(json.dumps({"mode": "ode", "input": "y'' + y = 0"}).encode())
try:
    print(ctypes.string_at(ptr).decode())
finally:
    lib.ode_free(ptr)
```

From Dart: `NativeEngine.instance.solveOde("y' = y")` (primary result from `primary?.pretty`). `ode_core_version()` and the `engine` field are useful in diagnostics.

## 6. Versioning, safety and limits

- Adding a response field is compatible and clients must ignore unknown fields; changing the meaning or removing an existing field raises the major version.
- The JSON parser is bounded and recursive; the math parser has depth limit 200; no input code is executed (only an AST is built) and `ode_solve` does not mutate the input string.
- Advanced complex matrices accept up to 80×80 with `i`/`j`, real dense input up to 200×200 and sparse input up to 20,000 rows/columns and 400,000 nonzeros; iterative solvers report diagnostics at their step limit. `bad_request`, `unsupported_form` and `geom_*`/`linalg_*`/`prob.*` codes are stable errors.

## 7. Topic workbenches (`mode: "topic"`)

Each workbench is called as `{"mode":"topic","topic":"<id>",...}`; an omitted key takes the workbench default, and list-shaped fields (`data`, `points`, `edges`, `table`, `matrix` and similar) reject empty strings. Responses always include `steps` with `title_key`/`note_key`/`params`, `checks` with `name_key`/`detail_key`/`ok`, and `error.<code>` on failure; calculations are exact unless `closed_form=false` and a numeric warning is explicitly reported.

- **Linear algebra (60 tools, 11 groups):** matrices/elimination, vector spaces, orthogonality, eigenvalues, positive definite/SVD, numerical linear algebra, optimisation/games, matrix arithmetic, dense numerical methods, sparse iterative solvers and advanced methods. Guided workbenches are `linalg_complex_hermitian`, `linalg_schur_polar`, `linalg_generalized_eigen`, `linalg_jordan`, `linalg_preconditioning`, `linalg_krylov`, `linalg_low_rank`, `linalg_regularization`, `linalg_matrix_equations` and `linalg_matrix_functions`.
- **Geometry (42 `geom_*` engine topics including `geom_complex_plane`, 41 exposed as app workbenches, plus three 3D workbenches):** plane lines/triangles/circles/polygons/similarity; 3D vectors, lines/planes/spheres and solids; conics, quadrics, transformations, intersection, convex hull, Bezier/B-spline/NURBS, Delaunay/Voronoi, meshes, curvature, Frenet frames, geodesics and Riemannian metrics. `geom_conic_properties` and `geom_riemann_metric` belong to geometry, not probability; `geom_pmf`/`geom_cdf` remain discrete probability.
- **Trigonometry/calculus/ODE/PDE and models:** derivative/integral/limit/series/optimisation/theorems, first- and higher-order equations, Laplace/Fourier transforms, systems, portfolios, matrix dynamics, heat/wave/Laplace/transport PDEs and finite-difference grids.
- **Discrete:** number theory, combinatorics, recurrences (including `task=master`/`akra`, complex roots and `task=linear`), `discrete_gcd` (Euclidean/Bezout/Diophantine), `discrete_genfunc` (recurrence/rational/convolution), `discrete_group` (Cayley/permutation/subgroup/review) and graphs (`discrete_graph_paths`: DFS/topological/SCC; Kruskal/Prim MST; Dijkstra/Bellman-Ford/Floyd shortest paths; flow).
- **Probability and statistics:** `prob_joint` (tables up to 12×12, marginals/conditional/independence/LOTUS), `prob_expectation` (pmf/pdf, moments, mgf/cgf), `prob_more_distributions` (uniform, exponential, Weibull, lognormal, Cauchy, Laplace, Pareto, multinomial/bivariate normal; density/CDF/moments/quantiles/memoryless/relations), `prob_estimation` (moments/mle/bias/fisher/crlb/sufficiency), `prob_tests_proportion` (one/two proportions, exact binomial, Fisher, McNemar) and `prob_regression_multiple` (fit/tests/vif/poly/logistic). Common errors: `bad_arguments`, `not_evaluable`, `number_too_large`, `not_integrable`, `prob.moment_undefined`, `prob.memoryless_not_applicable`; warnings `warning.prob_*` and `warning.reg_logistic_numeric`.
- **Geometry contract:** `geom_bezier_spline` uses `degree` (1–10), `knots` ($n+p+2$ nondecreasing knots with multiplicity at most $p+1$), positive `weights` and `t` in $[U_p,U_{n+1}]$; `insert` inserts a knot with the de Boor algorithm and returns `basis`, `basis_grid`/`basis_i`, `segment_control` and `elevated_control`. `geom_conic_properties` takes rational coefficients `a..f` and `task` in `elements`/`polar`/`tangents`/`reflection`; `geom_riemann_metric` takes metric `guu/guv/gvv` and `task` in `all`/`christoffel`/`curvature`/`geodesic`; `bad_arguments`/`geom_bad_data`/`geom_bad_expression`/`geom_*` codes cover invalid input.

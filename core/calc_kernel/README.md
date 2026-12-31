# Calculator kernel

`core/calc_kernel/` is the general calculator kernel shared with the app and notebook. It owns the action registry, human parser, expression/IR LaTeX renderer, JSON contract, C ABI and the workbench bridge. The kernel links against `odecore` so matrix workbenches and the advanced linear-algebra layer have one implementation.

## Build and test

```bash
./scripts/common/build_core.sh
./core/build/calc_kernel/calc_kernel_test
./core/build/calc_kernel/human_parser_test
```

Tests call the same action registry and JSON entry point as the app. The advanced linear-algebra regression block is `ADV-LA-001` in `test/test_main.cpp`.

## Geometry workbenches

All 42 geometry topics are available as notebook/calculator actions named `geom_<topic>` (for example `geom_line_2d`, `geom_solids_3d`, `geom_surface_curvature`, `geom_bezier_spline`, `geom_polygon_clip`, `geom_complex_plane`). The catalogue lives in `src/kernel/geometry_actions.hpp`. They are `auto` actions resolved from the call name and also work as explicit actions. Arguments use `key=value` syntax:

```text
geom_line_2d(a1=1,b1=-1,c1=0,a2=1,b2=1,c2=-2,x0=3,y0=0)
geom_solids_3d(solid=sphere,r=2)
geom_polygon_clip(subject=[[0,0],[4,0],[4,4],[0,4]],window=[[1,1],[3,1],[3,3],[1,3]])
```

Argument values keep their original exact text (`pi/3`, `sqrt(2)`, `1/2`) and are also exposed numerically when they parse as finite numbers. Call splitting tracks parentheses and brackets, not quotes, so a value containing top-level commas must be bracket-wrapped (`points=[[0,0],[1,2],[2,0]]`). Malformed arguments return `geom_bad_data`; solver failures return the geometry `diagnostic_code` (`geom_parallel_lines`, `geom_unknown_solid`, ...) with no invented result. Geometry answers are never `numeric_only`; approximate workbenches report `ok`/`verified` with `closed_form=false` and keep their diagnostics and proof steps. Proof steps expose their catalogue key through `rule_id`. Session environment variables never rewrite geometry argument keys or shadow geometry action names. `geom_pmf` and `geom_cdf` remain discrete probability actions, not geometry topics.

Geometry results are implemented in `core/src/geometry/` and dispatched through `ode::solveTopic`; the kernel bridge is `src/workbenches/workbench_bridge.cpp`.

## Advanced linear-algebra actions

All actions are available as both explicit actions and human-parser calls (for example `schur([[1, 2], [3, 4]])`). The registry canonicalizes aliases before execution.

| Action | Alias | Result |
|---|---|---|
| `hermitian_transpose` | `conj_transpose` | matrix, LaTeX adjoint `A^H` |
| `is_hermitian`, `is_unitary` | — | boolean result plus defect certificate |
| `complex_qr` | — | structured `[Q, R]` |
| `complex_cholesky` | — | lower triangular factor |
| `hermitian_eigen` | — | structured `[lambda, V]` |
| `schur` | — | structured `[Q, T]` |
| `polar` | — | structured `[U, P]` |
| `qz` | — | structured `[Q, Z, S, T]` |
| `generalized_eigen` | — | computed `lambda` plus `[Q, Z, S, T]` and infinite eigenvalues |
| `jordan` | — | structured `[P, J]` |
| `ldlt` | — | structured `[L, D, P]` |
| `sparse_preconditioned_solve` | — | solution vector, residual and preconditioner metadata |
| `lanczos`, `arnoldi` | — | structured `[lambda, V]` |
| `randomized_svd` | — | structured `[U, S, V]` and approximation error |
| `tikhonov`, `tsvd` | — | regularized solution vector |
| `sylvester` | — | solution matrix `X` |
| `riccati` | — | stabilizing solution matrix `X` |
| `matrix_sqrt`, `matrix_log` | — | principal matrix function |

The same bridge also registers `linalg_tensor_ops` (`operation=kronecker|hadamard|vec`), `linalg_matrix_calculus` (`operation=trace_power|det_jacobi`), `linalg_gershgorin`, `linalg_eigen_transforms`, `linalg_perturbation`, `linalg_structured` (`kind=vandermonde|circulant`), `linalg_markov` and `linalg_orthogonal`.

Complex entries use `i` or `j`; rows are separated by `;` and entries by `,`. Structured factors are emitted as nested `irList` values (rendered as parenthesized tuples in LaTeX) so callers can read each matrix separately. `hermitian_transpose` renders its argument with the `^{H}` adjoint; decimal calls carry the requested precision so LaTeX output agrees with the decimal expression.

Examples:

```text
conj_transpose([[1, i], [-i, 2]])
is_hermitian([[1, i], [-i, 2]])
complex_qr([[1, i], [0, 2]])
schur([[1, 2], [3, 4]])
polar([[1, 2], [3, 4]])
qz([[1, 0], [0, 2]], [[2, 1], [0, 1]])
generalized_eigen([[1, 2], [3, 4]], [[2, 0], [0, 1]])
jordan([[2, 1], [0, 2]])
ldlt([[0, 1, 1], [1, 0, 1], [1, 1, 0]])
sparse_preconditioned_solve([[4, 1], [1, 3]], [5, 4], "pcg")
lanczos([[4, 1], [1, 3]], 50, 1e-10)
arnoldi([[1, 2], [3, 4]], 50, 1e-10)
randomized_svd([[1, 2, 3], [4, 5, 6], [7, 8, 9]], 2, 2, 1)
tikhonov([[1, 0], [0, 0.01], [0, 0]], [1, 1, 0], 0.1)
tsvd([[1, 0], [0, 0.01], [0, 0]], [1, 1, 0], 0.01)
sylvester([[1, 2], [0, 3]], [[-2, 1], [0, -4]], [[1, 0], [0, 1]])
riccati([[-1, 1], [0, -2]], [[1, 0], [0, 1]], [[1, 0], [0, 1]], [[1, 0], [0, 1]])
matrix_sqrt([[4, 1], [1, 3]])
matrix_log([[4, 1], [1, 3]])
```

Malformed matrices, dimension mismatches, non-Hermitian inputs to `complex_cholesky`/`hermitian_eigen`, branch-cut eigenvalues for `matrix_sqrt`/`matrix_log`, singular Sylvester pencils and non-convergent iterations return stable `linalg_*` diagnostic codes; the app resolves those through `error.<code>` translation keys. All numerical outputs are checked for finiteness and residuals before they are reported.

## Limits and complexity

Dense complex inputs are capped at 80×80 (real dense workbench input at 200×200); sparse input is capped at 20,000 rows/columns and 400,000 nonzeros. Dense QR/Schur/polar/QZ/SVD/LDLT and matrix functions are O(n³) with O(n²) memory. Sparse iterative solves are O(nnz) per iteration with restart 2–200; Lanczos/Arnoldi use full reorthogonalization and a step guard. Randomized SVD caps oversampling at 20 and power iterations at 6. Every tolerance is scaled by the input norm and every result is checked with `std::isfinite`.

## References

Golub & Van Loan (4th ed.), Higham *Functions of Matrices* and *Accuracy and Stability of Numerical Algorithms*, Saad *Iterative Methods* and *Numerical Methods for Large Eigenvalue Problems*, Halko–Martinsson–Tropp (2011), Bartels–Stewart (1972), Byers (1987), Horn–Johnson and Trefethen–Bau. The kernel follows the repository's portable C++17 rules; no GCC-only builtins are introduced in the advanced path.

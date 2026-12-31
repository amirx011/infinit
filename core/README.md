# Core engine

`core/` is the C++17 mathematical engine shared by the Flutter app, the
notebook, the scanner review flow and the calculator kernel. It builds two
libraries: `libodecore.a` and `lib/libodecore.so`, plus the regression
executables under `core/build/`.

## Build and test

```bash
./scripts/common/build_core.sh          # configure and build everything in core/
ctest --test-dir core/build --output-on-failure
./core/build/odetest_linear             # focused linear-algebra suite
./core/build/calc_kernel/calc_kernel_test
```

`build_core.sh` uses CMake, Ninja and a C++17 compiler; the optional ONNX
recognizer is controlled with `INFINIT_RECOGNIZER`. Nothing in the core depends
on GCC-only builtins. Wide integer helpers, overflow checks and all numerical
routines are portable C++17.

## Source map

See [`src/README.md`](src/README.md) for the domain layout. The linear-algebra
domain lives in `src/algebra/linear_algebra/`:

- `linalg.cpp`, `core_topics.cpp`, `decompositions.cpp`, `extensions.cpp`,
  `numeric_methods.cpp`, `numeric_decompositions.cpp`, `numeric_spectral.cpp`,
  `games_and_spectral.cpp` — exact rational workbenches and dense numerical
  tools; other workbench units: `core_helpers.cpp`, `matrix_dynamics_*.cpp`,
  `optimization.cpp`, `structured_analysis.cpp`, `tensor_calculus.cpp`,
  `vector_applications.cpp`;
- `advanced.cpp` — public `linalg_adv` sparse-solve API; sibling `advanced_*.cpp`
  units: `advanced_common.cpp`, `advanced_complex.cpp`,
  `advanced_dense_decompositions.cpp`, `advanced_eigenvalues.cpp`,
  `advanced_exact_topics.cpp`, `advanced_forms.cpp`, `advanced_functions.cpp`,
  `advanced_jordan.cpp`, `advanced_schur.cpp`, `advanced_sparse.cpp`,
  `advanced_sparse_complex.cpp`, `advanced_sparse_iterative.cpp`,
  `advanced_sparse_matrix.cpp`, `advanced_sparse_preconditioners.cpp`;
- `advanced_topics.cpp` — the ten educational workbench topics;
- `advanced_linear.hpp` is the public advanced API and
  `advanced_linear_detail.hpp` keeps internal helpers private.

Every advanced solver returns a stable failure code, guards its outputs with
`std::isfinite`, scales tolerances by matrix/vector norms and exposes residual
certificates. The workbench wrappers attach `addCheck(...)` records and pass
through `syncVerified(r)`.

## Advanced linear algebra

### Complex and Hermitian foundations

`complexQr`, `complexCholesky`, `hermitianEigen`, `adjoint`, `isHermitian` and
`isUnitary` work on `std::complex<double>` matrices. The complex parser accepts
`i` or `j`; matrices use `;` between rows and `,` between entries.

### Normal and spectral forms

`complexSchur`, `polarDecomposition`, `qzDecomposition` and
`jordanDecomposition` return the factors used by the workbenches. Jordan form
clusters eigenvalues on the Schur diagonal, finds rank-revealing nullspace
chains with SVD and works through the defective real and complex conjugate
cases.

### Sparse and structured solvers

`ldltDecomposition` is a symmetric-indefinite Bunch–Kaufman factorization with
1×1 and 2×2 pivots. `sparsePreconditionedSolve` accepts `ic0`, `ilu0`, `auto`
or no preconditioner and drives `sparseCg`, `sparseBiCGStab` or `sparseGmres`.
`lanczosEigen` and `arnoldiEigen` use full reorthogonalization.
`randomizedSvd` is the HMT11 range finder with deterministic `std::mt19937`
sampling, optional oversampling and power iterations.

### Regularization, equations and functions

`tikhonovSolve` and `tsvdSolve` use the SVD filter factors. `solveSylvester`
uses complex Schur triangular solves; `solveRiccatiCare` uses the Hamiltonian
Schur form and stable invariant subspace. `matrixSqrt` and `matrixLog` operate
on the real/complex Schur form; the principal square root rejects non-positive
real eigenvalues and the principal logarithm rejects zero or negative-real
eigenvalues with a branch-cut diagnostic.

### Dimension and complexity limits

| Operation | Limit | Dense/sparse cost |
|---|---|---|
| Complex matrix input | 80×80, 2,000,000 characters | memory-bound parsing |
| Real dense input | 200×200 | O(n²) storage |
| Complex QR / Cholesky / Hermitian eigen | 80×80 | O(n³), O(n²) memory |
| Schur / polar / QZ / Jordan | 80×80 | O(n³) dense; Jordan uses SVD chains |
| LDLT | 200×200 | O(n³) worst case, symmetric storage |
| Sparse solve | 20,000 rows/columns, 400,000 nonzeros, 100,000 iterations | O(nnz) per iteration; GMRES restart 2–200 |
| Lanczos / Arnoldi | matrix dimension, 100,000-step guard | O(nnz·k + n·k²) with full reorthogonalization |
| Randomized SVD | rank ≤ min(m,n), oversampling ≤ 20, power iterations ≤ 6 | O(mn·(k+oversampling)) per pass |
| Regularization / matrix equations / functions | 80×80 complex, 400-vector RHS | O(n³) Schur/SVD |
| Preconditioning topic | real dense input up to 200×200 | two SVDs plus direct Tikhonov solve |

All tolerances are relative to the input scale (for example
`max(1e-300, ||A||, |entry|)`), never absolute constants; very small scales
(`10^-15`) and very large scales (`10^12`) are covered by `core/test/test_linear.cpp`.

## Primary references

The implementation follows Golub & Van Loan *Matrix Computations* (4th ed.)
for QR, Schur, QZ, SVD, polar and Bunch–Kaufman; Higham *Functions of Matrices*
for matrix square root/logarithm; Saad *Iterative Methods* and *Numerical
Methods for Large Eigenvalue Problems* for IC(0)/ILU(0), Krylov methods and
reorthogonalization; Halko, Martinsson & Tropp (SIAM Review 2011) for
randomized SVD; Bartels & Stewart (CACM 1972) for Sylvester; Byers (LAA
1987) for Riccati; Horn & Johnson *Matrix Analysis* for Jordan and Hermitian
theory; Trefethen & Bau for the geometric intuition used in the diagrams.

## Workbench topics and actions

The core registers the topics `linalg_complex_hermitian`, `linalg_schur_polar`,
`linalg_generalized_eigen`, `linalg_jordan`, `linalg_preconditioning`,
`linalg_krylov`, `linalg_low_rank`, `linalg_regularization`,
`linalg_matrix_equations` and `linalg_matrix_functions`. Their default inputs,
field names and certificates are the source of truth for the Flutter
catalogue and `core/calc_kernel`.

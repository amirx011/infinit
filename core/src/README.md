# Core source map

Sources under `core/src/` are grouped by the mathematical domain they serve.
Headers are included from the `core/src` root with their full domain path
(for example `#include "foundation/expression/expr.hpp"`). Each domain keeps
its cross-translation-unit declarations in a local `internal.hpp`.

```
foundation/
  expression/       AST, Rational, parser, algebra, strong simplify, polynomials
  model/            public Result/Step/Check model (solver.hpp)
  numeric/          exact rational helpers, RPN evaluator and numeric certificates
  presentation/     LaTeX conversion/document, localization, step hints, topics request
algebra/
  linear_algebra/   symbolic matrices, decompositions, spectral/numeric and advanced complex/sparse methods
                    (advanced.cpp keeps the public linalg_adv sparse-solve API; advanced_exact_topics.cpp,
                    advanced_dense_decompositions.cpp, advanced_eigenvalues.cpp, advanced_sparse_matrix.cpp,
                    advanced_sparse_preconditioners.cpp, advanced_sparse_iterative.cpp and
                    advanced_sparse_complex.cpp hold the implementation; shared hidden declarations in internal.hpp.
                    numeric_methods.cpp covers iterative solvers/LP/matrix games; numeric_decompositions.cpp covers
                    positive definite/SVD/norms; numeric_spectral.cpp covers power iteration/QR;
                    matrix_dynamics_topics.cpp covers linear systems, with matrix_dynamics_algebra.cpp,
                    matrix_dynamics_eigen.cpp, matrix_dynamics_phase_portrait.cpp and
                    matrix_dynamics_critical_points.cpp for matrix/eigen/plane-dynamics topics)
analysis/
  calculus/         differentiation, integration, limits, calculus applications/topics
  special_functions/ Bessel, Legendre, Laguerre, Chebyshev, quadrature helpers
  transforms/       Laplace/Fourier transform workbench
                    (transforms.cpp covers trig normalization and forward Laplace;
                    transforms_inverse_laplace.cpp inverse Laplace/rational decomposition;
                    transforms_laplace_properties.cpp derivative/IVP/step/forcing/impulse;
                    transforms_fourier.cpp convolution and Fourier transforms)
differential_equations/
  ode/              classification, first/higher-order solvers, series, linear systems
                    (higher_order.cpp + undetermined_coefficients.cpp, variation_of_parameters.cpp,
                    order_reduction.cpp, cauchy_euler.cpp)
  pde/              heat, wave, Fourier and separation-of-variables series
                    (pde_advanced.cpp + pde_heat_kernel.cpp, pde_characteristics.cpp,
                    pde_polar_spherical.cpp, pde_poisson_helmholtz.cpp, internal.hpp;
                    pde_numeric.cpp covers Crank–Nicolson/ADI heat, pde_numeric_explicit.cpp
                    covers explicit wave/MOL/Poisson solvers, pde_numeric_topics.cpp covers
                    series helpers and numeric PDE topic workbenches)
  boundary_value/   BVP and orthogonal special series
                    (bvp_advanced.cpp + bvp_shooting.cpp, bvp_collocation.cpp, bvp_beam.cpp,
                    bvp_symbolic.cpp, internal.hpp)
  dynamical_systems/ phase portraits and stability
  workbenches/      ODE/PDE application calculators
geometry/
  plane/            basic 2D geometry
                    (geometry_basic.cpp + geometry_lines.cpp, geometry_triangles.cpp,
                    geometry_circles.cpp, geometry_polygons.cpp, geometry_similarity.cpp, internal.hpp)
  solid/            3D vectors, planes, solids, spheres
  analytic/         conics, quadrics, transforms, least squares, SVD
  projective/       projective geometry, convex hull, clipping, Bezier, meshes
  differential/     curves, surfaces, Christoffel symbols and Riemannian metrics
discrete_mathematics/
  engine/           exact number theory, combinatorics, recurrences, logic, graphs
  workbenches/      discrete-mathematics topic calculators
probability/
  engine/           exact probability distributions and expectation primitives
                    (probability.cpp + probability_numeric.cpp, probability_statistics.cpp,
                    probability_markov.cpp; existing expectation.cpp/joint.cpp; shared hidden
                    declarations in internal.hpp)
  workbenches/      conditioning, distributions, Markov chains and moments
                    (more_distributions.cpp keeps parsing/certificate helpers and the dispatcher;
                    more_distributions_univariate.cpp covers univariate families;
                    more_distributions_multivariate.cpp covers multinomial, bivariate normal and family relations)
statistics/
  workbenches/      estimation, hypothesis tests and multiple regression
visualization/
  plotting/         sampling, domains, vector fields, surfaces, scenes, 3D meshes
workbenches/
  topics.cpp        top-level topic dispatcher
  discrete_probability/ discrete/probability topic dispatcher and shared parsing
api/
  api.cpp           JSON C ABI entry point; JSON, request and response helpers
```

Sources are compiled through the domain OBJECT libraries in
`core/CMakeLists.txt` and linked once into both `odecore` (static) and
`odecore_shared` (`libodecore.so`). The public C ABI headers remain in
`core/include/`.

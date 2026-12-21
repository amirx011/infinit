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
analysis/
  calculus/         differentiation, integration, limits, calculus applications/topics
  special_functions/ Bessel, Legendre, Laguerre, Chebyshev, quadrature helpers
  transforms/       Laplace/Fourier transform workbench
differential_equations/
  ode/              classification, first/higher-order solvers, series, linear systems
  pde/              heat, wave, Fourier and separation-of-variables series
  boundary_value/   BVP and orthogonal special series
  dynamical_systems/ phase portraits and stability
  workbenches/      ODE/PDE application calculators
geometry/
  plane/            basic 2D geometry
  solid/            3D vectors, planes, solids, spheres
  analytic/         conics, quadrics, transforms, least squares, SVD
  projective/       projective geometry, convex hull, clipping, Bezier, meshes
  differential/     curves, surfaces, Christoffel symbols and Riemannian metrics
discrete_mathematics/
  engine/           exact number theory, combinatorics, recurrences, logic, graphs
  workbenches/      discrete-mathematics topic calculators
probability/
  engine/           exact probability distributions and expectation primitives
  workbenches/      conditioning, distributions, Markov chains and moments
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

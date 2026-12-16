<p align="center">
  <img src="docs/images/overview.png" alt="Infinit Lab: the dark desktop workbench with an exact solution and its steps, a direction field and a determinant on a phone, under the line Exact answers. Every step." width="100%">
</p>

<h1 align="center">Infinit Lab</h1>

<p align="center">
  <a href="https://github.com/amirx011/infinit/releases/latest"><img src="https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20Android-0f172a?style=flat-square" alt="Linux, Windows and Android"></a>
  <img src="https://img.shields.io/badge/Flutter-3.47-02569B?logo=flutter&logoColor=white&style=flat-square" alt="Flutter 3.47">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square" alt="C++17">
  <img src="https://img.shields.io/badge/license-Apache%202.0-475569?style=flat-square" alt="Apache 2.0 license">
</p>

Infinit Lab is a desktop and mobile workbench for differential equations, calculus, linear algebra and a general exact calculator. It solves a problem symbolically in a native C++17 engine, then shows the answer together with its graph and the steps that produced it: the family it recognised, the substitution it used, and the check that puts the result back into the equation. There is no hidden numeric guess behind a symbolic answer; when no exact method fits, the app says so, and for non-linear second-order equations it offers a clearly labelled RK4 approximation instead.

The same engine and the same interface run on Linux, Windows and Android. A
Colab-style notebook sits beside the tool pages for calculations that grow one
line at a time: type `diff(x^2)`, `integral(x^5 + x^2*y)dx`, a matrix
determinant, a probability mass or a differential equation in a cell and run it.

<p align="center">
  <img src="docs/images/mobile.png" alt="The same solved equation on a phone in light mode and in dark mode, two tilted phone frames side by side" width="100%">
</p>

## What it does

### Differential equations

- **First order:** separable, exact, first-order linear, Bernoulli, homogeneous, integrating factor, Riccati, Clairaut, Lagrange, and equations solved by a linear substitution.
- **Higher order:** constant-coefficient equations of second and higher order, direct integration, and order reduction for equations missing `x` or `y`.
- **Every family, not just the first match:** each family the equation belongs to is listed with its derivation, potential function and substitution.
- **Direction field:** after a solve, the graph tab plots the slope field and a family of solution curves; higher-order equations get sampled RK4 trajectories instead.

### Calculus

- **Derivatives:** up to order 10, with the rules shown step by step.
- **Integrals:** indefinite integrals through tables, substitution, integration by parts, rational functions and trigonometric powers.
- **Series:** Taylor and Maclaurin polynomials with the Lagrange remainder.
- **Geometry of a curve:** area between curves, volumes of revolution, and arc length.
- **Multivariable:** partial derivatives, gradients, the Laplacian and directional derivatives.

### Integrals and series

Monotonicity, concavity, inflection points and asymptotes; tangent and normal lines; extrema on a closed interval; related rates; the mean value theorems; L'Hôpital's rule; convergence tests with exact sums where a closed form exists.

### General calculator

- **Exact by default:** simplify, expand, factor, partial fractions, polynomial roots, equations and inequalities (including absolute values and rational functions), and trigonometric image sets with `pi*k` families.
- **Exact limits:** Gruntz leading-term analysis for finite and infinite limits, including one-sided limits, oscillation detection and logarithmic/radical differences.
- **Definite integrals:** singularity-aware Newton–Leibniz; interior poles, endpoint poles and semi-infinite trigonometric poles are reported as divergent, while integrable singularities such as `1/sqrt(x)` still converge.
- **Exact sums and products:** geometric and p-series, finite polynomial/Faulhaber sums, factorial products and constant powers.
- **Matrices:** exact Bareiss determinant, Gauss–Jordan inverse, rank and multiplication.
- **No silent numeric fallback:** when a form has no closed form, the response carries `closed_form = false` and a stable diagnostic code instead of a rounded value.

The calculator runs inside the same native engine and the same six-language interface as the rest of the app. It communicates through one small C ABI, so the Flutter layer never re-parses a result to decide what to show next.

### Notebook

The notebook is a Colab-style scratchpad for exact math. Every cell holds one
plain-text expression, a definition reaches every cell run after it, and a cell
runs on demand: its run button, `Ctrl+Enter`, or **Run all**. A new notebook
opens empty; no example is preloaded into a cell. Re-running a definition marks
the answers that used it as stale until they run again, and deleting a
definition cell removes its names from the session.

Write `f(x) := x^3 - 3*x` or `a := 2` to define a function or a variable. A
single `=` is kept for equations, so `x^2 - 4 = 0` solves instead of assigning.
The same engine and the same exact-only policy as the rest of the app answer the
cells.

| Subject | What to type | Example |
|---|---|---|
| Derivative | `diff(expr)`, `diff(expr, x)`, `diff(expr, x, order)` | `diff(x^2)` → `2*x` |
| Integral | `integral(expr, x)`, `integral(expr, x, a, b)`, or the textbook form `integral(expr)dx` | `integral(x^5 + x^2*y)dx` |
| Limit | `lim(expr, x->a)` | `lim(sin(x)/x, x->0)` |
| Series | `taylor(expr, x, a, order)` | `taylor(sin(x), x, 0, 3)` |
| Equation | `solve(equation)` or the equation on its own | `solve(x^2 - 4 = 0)` |
| Matrix | `[[row], [row]]` inside `det`, `inverse`, `rank`, `rref`, `transpose`, `eigenvalues` | `det([[1, 2], [3, 4]])` → `-2` |
| Discrete | `comb`, `perm`, `derangement`, `bell`, `catalan`, `stirling1`, `stirling2`, `partition`, `isprime`, `prime_factor`, `gcd`, `lcm`, `modinv`, `crt` | `comb(5, 2)` → `10` |
| Probability | `binom_pmf`, `binom_cdf`, `geom_pmf`, `poisson_cdf`, `norm_cdf`, `bayes`, `total_prob` | `binom_pmf(10, 5, 1/2)` → `63/256` |
| Statistics | `describe`, `pearson`, `linreg`, `ttest1`, `chisq_gof`, `ci_mean` | `linreg(1,2,3,4,5;2,4,6,8,10)` |
| Differential equation | `dsolve(equation)` | `dsolve(y' = x*y)` |
| Geometry | coordinate algebra and determinants; dedicated drawings stay on the geometry pages | `det([[0,0,1],[4,0,1],[0,3,1]])` → `12` |

Rules for a cell:

- Type plain text, not LaTeX. `^` is a power, `*` or juxtaposition multiplies,
  `pi` and `e` are constants, and brackets group.
- Arguments are separated by commas. A semicolon separates the paired samples
  in `pearson(1,2,3;4,5,6)` and in `linreg(...)`.
- The integral differential is optional and may be attached or spaced:
  `integral(x^2, x)`, `integral(x^2) dx` and `integral(x^2)dx` are the same
  request. Add `from 0 to 1` for a definite integral.
- A cell that has no closed form reports a coded diagnostic instead of a
  rounded guess, exactly like the calculator.

The task-oriented input guide, with the exact text to type for each operation,
is [`docs/input-guide.md`](docs/input-guide.md). The session model, execution
order, stale rules and phased plan are in
[`docs/notebook-architecture.md`](docs/notebook-architecture.md).

### Linear algebra

A standalone section with **30 tools in six groups**, each with a worked example and a graph or matrix output:

| Group | Tools |
|---|---|
| Matrices | rank, exact determinant, inverse, LU |
| Vector spaces | span, independence, basis, coordinates, change of basis, subspaces, the graph of a matrix |
| Orthogonality | projection, Gram–Schmidt, QR, least squares, orthogonal complement, the discrete Fourier transform |
| Eigenvalues | diagonalisation, matrix powers, similar matrices, the matrix exponential, the spectral theorem |
| Positive definite | positive-definite tests and the SVD |
| Numerical and optimisation | norms and conditioning, power iteration, the QR algorithm, iterative linear solvers, linear programming, 2×2 matrix games |

Six of the study library's articles cover fields, vector spaces, linear transformations, determinants, rational and Jordan forms, and inner-product spaces.

### Models and transforms

Linear systems and phase portraits, critical points and stability, Lotka–Volterra, Laplace and inverse Laplace transforms, discontinuous forcing and impulses, convolution, Fourier series and transform, Euler, Heun, RK4 and Adams–Bashforth methods with error and convergence, growth and decay, Newton cooling, logistic growth, mixing, spring-mass systems, damped oscillation, circuits, free fall. A partial-differential-equations group covers transport, characteristics, classification, separation of variables, and the heat, wave and Laplace equations on a rectangle.

### Discrete mathematics and probability

Counting, Stirling and Bell numbers, partitions with Ferrers diagrams, CRT and modular inverses, primality and 64-bit factorisation, truth tables with Quine–McCluskey minimisation, relations and graph algorithms, plus the binomial, Poisson, hypergeometric, geometric and negative-binomial families, Bayesian updating, descriptive statistics, correlation and regression, hypothesis tests with a shaded rejection region, ANOVA and Markov chains. Linear recurrences report the exact term and a closed form for rational, repeated and complex roots; the same page solves divide-and-conquer recurrences with the Master theorem or Akra–Bazzi and returns the Θ growth class with its case.

### Geometry

A geometry section of 39 tools, each with a worked example and a drawing or numeric report, grouped by subject:

- **Plane geometry:** lines, the triangle solver and its centres, circle theorems, polygon metrics, similarity ratios, 2D transformations, and conic classification.
- **Solids and coordinates:** solids, 3D vectors, line–plane intersections, the sphere, coordinate conversion, quadric classification, and quadratic forms.
- **Curves:** curvature and torsion, the osculating circle and evolute, the Frenet frame, arc-length reparametrisation, isoclines, and the geometry of a phase plane.
- **Surfaces:** tangent plane, first and second fundamental forms, Gaussian and mean curvature, surface curves, Christoffel symbols, geodesics, and global surface properties.
- **Computational geometry:** least-squares fitting, barycentric coordinates, resultants and elimination, Bézier and spline curves, Voronoi/Delaunay diagrams, Sutherland–Hodgman polygon clipping, convex hulls, mesh simplification, and 2D projective geometry.
- **ODE geometry:** Wronskians, envelopes, and orthogonal and oblique trajectories.

The **3D engine** meshes an implicit surface `F(x, y, z) = 0` into triangles, samples space curves and parametric surfaces, and draws them in an interactive view: one-finger drag orbits, two-finger drag pans, and pinch zooms. A capped mesh is reported instead of silently truncating the surface.

### Math scanner

Handwriting and photos are read on the device by one neural formula recognizer: the page is decoded to grayscale without binarization, an INT8 ONNX vision encoder reads it, and a greedy decoder emits LaTeX that a deterministic converter turns into the app's expression syntax, `kind` and module fields. The in-app handwriting board renders strokes onto a clean page and sends it through the same model. Whole-expression alternatives come from an optional second beam request on the review screen.

Nothing is uploaded and no image leaves the device. The runtime and the INT8 weights ship with the app, so it works offline from the first launch.

### Study library

A standalone English library of 25 articles with key ideas, the full explanation, two worked examples and a list of common mistakes, covering calculus, differential equations, transforms, series, systems, numerics, linear algebra and geometry. Twelve articles carry an interactive 3D figure, and every figure keeps a static SVG poster when WebGL2 is unavailable. It is one self-contained HTML file (`app/assets/study/study_site.html`) opened in the app's offline in-app browser from the drawer, so it works offline and keeps the app shell free of article chrome. Desktop platforms without a WebView implementation fall back to the system browser. The source lives in the private [`amirx011/infinit-study`](https://github.com/amirx011/infinit-study) repository; `scripts/common/stage_study_site.sh` stages a verified release asset before a build (see [`docs/study/library.md`](docs/study/library.md)).

The site is built in the private `infinit-study` repository with React and three.js inlined into the output; KaTeX renders every formula to MathML at build time, so the page makes no network request. Article links use stable IDs (`#/article/laplace`), and older bookmarks that point at the retired in-app pages fall back to Home. Worked examples can hand an expression back to the solver through `infinit://solve?expr=...`.

### Interface

Dark, light and system themes with six accent palettes, high-contrast mode, reduced motion and four text sizes. Six languages (English, Spanish, French, German, Persian and Russian), with Persian switching the whole layout to right-to-left. On desktop the header carries a command palette (`Ctrl K`) and a side-by-side workbench that can be resized; on phones the same workbench stacks into one column. Keyboard shortcuts, a spreadsheet-style matrix editor and touch-first controls share the same screens.

Navigation lives in the header and the hamburger drawer: **Lab**, **Search**, **All modules**, **Study library**, **Favorites**, **Notebook**, **Settings** and **About**, followed by quick links to the main areas. The Lab home is the subject map: differential equations, linear algebra, integrals and series, geometry, discrete mathematics, and probability and statistics each get one card. The notebook opens from the same drawer. There is no bottom dock, no permanent sidebar and no first-run tour. Everything is offline: preferences stay on the device and nothing is sent anywhere.

## Screens

<p align="center">
  <img src="docs/images/github/01-home-light.png" width="19%" alt="Home with the Ask bar and the six areas">
  <img src="docs/images/github/02-result-light.png" width="19%" alt="A solved equation with its exact answer and steps">
  <img src="docs/images/github/03-graph-dark.png" width="19%" alt="A direction field with a family of solution curves">
  <img src="docs/images/github/04-scan-light.png" width="19%" alt="Scan review before solving">
  <img src="docs/images/github/05-ink-dark.png" width="19%" alt="The handwriting board">
</p>
<p align="center">
  <img src="docs/images/github/06-desktop-result-dark.png" width="48%" alt="A solved equation on the desktop, with the solution path">
  <img src="docs/images/github/07-desktop-matrix-dark.png" width="48%" alt="A determinant on the desktop, with row-reduction steps">
  <img src="docs/images/github/08-desktop-curve-dark.png" width="48%" alt="A 3D space curve on the desktop">
  <img src="docs/images/github/09-desktop-surface-dark.png" width="48%" alt="A parametric surface on the desktop">
  <img src="docs/images/github/10-desktop-settings-dark.png" width="48%" alt="Theme, accent and reading settings on the desktop">
</p>

The English set above is five phone shots and five desktop shots, rebuilt with
`scripts/common/regenerate_github_images.sh` alongside the two hero images. The
Persian set for Myket lives in `docs/store/myket/`.

## Limitations

- **Exact, not approximate.** An integral with no elementary antiderivative stays as an exact `Integral(...)` node with `closed_form = false`; it is not replaced by a decimal.
- **Unsupported calculator forms fail explicitly.** Multiple absolute values in one inequality, non-factorable high-degree inequalities, symbolic products beyond constants/factorials and other forms without a closed form return a stable diagnostic code; they never fall back to a numeric estimate.
- **Unsupported forms fail explicitly.** A first-order equation outside the supported families returns `ode.f16` with the list of forms that were tried; a higher-order form outside the linear, direct-integration and missing-variable classes returns `ode.f14`. The engine does not guess.
- **Numerical fallback is limited.** Only non-linear second-order equations get the labelled RK4 path, with `numeric_only = true`; every other failed equation stays unsolved rather than switching silently to numbers.
- **Parser limits.** The expression parser has a depth limit (200). Implicit multiplication is accepted (`2x` means `2*x`); unsupported functions return `unknown_function`.
- **Scanner accuracy.** The recognizer is a small INT8 model. It is strongest on clear printed formulas and the in-app handwriting board, and it is not claimed to reach 90–100% on arbitrary handwritten pages. Every reading is shown for confirmation and can be edited, re-picked from its alternatives, or retyped before solving.
- **Translations.** English and Persian are hand-written; the other four catalogues still fall back to English for the keys listed in `reports/i18n_gaps.md`.

## Install

Download the files for your platform from the [latest release](https://github.com/amirx011/infinit/releases/latest).

### Linux

Four packages are published, all with the same build.

```bash
tar xzf infinit-lab-<version>-linux-x64.tar.gz   # portable folder
sudo apt install ./infinit-lab_<version>_amd64.deb   # Debian, Ubuntu, Mint
sudo dnf install infinit-lab-<version>-1.x86_64.rpm   # Fedora, RHEL, openSUSE
chmod +x infinit-lab-<version>-x86_64.AppImage && ./infinit-lab-<version>-x86_64.AppImage
```

The tarball is self-contained apart from the GTK 3 runtime; ONNX Runtime and the INT8 recognizer weights travel inside it. The bundled Linux build leaves the desktop camera feed out, so scan from a photo or the handwriting board. The `.deb` and RPM add `/usr/bin/infinit`, a menu entry and a desktop icon, so the app starts from the application menu; `apt` also pulls in the GTK runtime. The AppImage is a single file that needs no installation.

Install the runtime once if it is missing: `sudo apt install libgtk-3-0` on Debian or Ubuntu, `sudo dnf install gtk3` on Fedora.

To put the tarball on your `PATH` with a menu entry, without root:

```bash
./scripts/linux/install_linux.sh infinit-lab-<version>-linux-x64.tar.gz
```

This writes `~/.local/bin/infinit` and an **Infinit Lab** entry. Remove it with `./scripts/linux/uninstall_linux.sh`; add `--purge` to delete the saved settings too.

### Windows

Run `InfinitLab-<version>-Setup.exe` and follow the wizard. It does not need administrator rights and adds Start menu and optional desktop shortcuts.

The portable zip needs no installation: unpack it anywhere and keep `odecore.dll` next to `infinit.exe`, together with the runtime DLLs the zip ships (`onnxruntime.dll` when the recognizer is included, and `opencv_*.dll` for the desktop camera). Settings live in `%APPDATA%\infinit\settings.json`.

The published Windows build does not include the recognizer yet, because the Windows runtime staging has not been exercised on a release runner. That build has no scanner: photo and handwriting entry points report that the reader is unavailable. Build one with `$env:INFINIT_RECOGNIZER = '1'` before running `scripts\windows\build_windows.ps1`.

### Android

Open `infinit-lab-<version>-android.apk` on the phone and allow the installation when the file manager asks. It is a universal 64-bit build: the native engine, ONNX Runtime and the recognizer for ARM64 and x86_64 travel inside, so the same file installs on phones, tablets, Chromebooks and emulators. The per-architecture files below are the smaller choice. With a connected device:

```bash
adb install -r infinit-lab-<version>-android.apk
```

There is also one file per 64-bit phone architecture, for a smaller download:

| File | Device |
|---|---|
| `infinit-lab-<version>-android-arm64-v8a.apk` | Phones and tablets |
| `infinit-lab-<version>-android-x86_64.apk` | Emulators and Chromebooks |

There is no 32-bit ARM (`armeabi-v7a`) build and none is planned: the exact
engine computes in 128-bit integers, which clang cannot compile for 32-bit ARM,
and phones that are 32-bit only are no longer part of the install base.

Android 7.0 or newer.

## Build from source

You need Flutter 3.47.8 or newer with Dart 3.13.7 or newer, CMake 3.16 or newer, and a C++17 compiler. Linux desktop builds also need `clang`, `ninja`, `pkg-config` and the GTK 3 development files; Android builds need the Android SDK and NDK; Windows builds need Visual Studio 2022 C++ tools and Inno Setup. The Python tests use `sympy` and `pytest`.

```bash
./scripts/linux/build_linux.sh                        # Linux bundle
./scripts/android/build_android.sh                    # universal Android APK
powershell -File scripts\windows\build_windows.ps1    # Windows app and installer
```

The Android builds ship the ONNX formula recognizer by default: the runtime and
the INT8 weights are fetched, verified and bundled.  Size is not capped; the
universal APK carries one runtime per ABI and is simply larger.

```bash
scripts/common/fetch_scanner_model.sh                           # verified INT8 pair, ~31 MB
./scripts/android/build_android_apks.sh                          # one APK per CPU
INFINIT_NEURAL_REVIEW=1 ./scripts/android/build_android_apks.sh  # + beam alternatives
```

`INFINIT_RECOGNIZER=1` is the default on Android and Linux: it fetches ONNX
Runtime, stages the weights and builds the engine against the runtime. Add
`INFINIT_NEURAL_REVIEW=1` for beam alternatives in the review sheet.
`INFINIT_RECOGNIZER=0` builds an engine without the recognizer; the scanner is
then unavailable in that build (useful only for CI that exercises the rest of
the app).

```bash
INFINIT_NEURAL_REVIEW=1 ./scripts/linux/build_linux.sh
```

Windows keeps the recognizer opt-in for now:

```powershell
$env:INFINIT_RECOGNIZER = '1'
powershell -ExecutionPolicy Bypass -File scripts\windows\build_windows.ps1
```

Linux needs a local GTK sysroot when the distribution ships only the runtime: `./scripts/linux/setup_gtk_sysroot.sh` builds one without root access. Android release APKs are signed with `app/android/infinit-release.jks` through `app/android/key.properties`; both files are ignored by Git, and `scripts/android/verify_apk_signature.sh` checks the result.

Run the whole test suite with `./scripts/common/run_tests.sh`. The store screenshots are regenerated from the real widget tree:

```bash
cd app && INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
python3 scripts/common/make_store_assets.py
```

## Project structure

The large modules are split into focused files, but the public entry points
stay where callers expect them:

```
app/lib/
  main.dart                  shell facade: InfinitApp, HomeScreen and its state
  app/shell/                 navigation, command palette, header, home, status bar, state
  src/shared/                cross-domain models, catalog, widgets, charts, editor, i18n, UI/UX
  src/engine/                FFI/isolate bridge to the native engine
  src/domains/               vertical slices: calculus, differential_equations,
                             linear_algebra, geometry (each owns its pages/data/widgets)
  src/features/              scanner, study, notebook, saved, settings, about
  test/                      widget, golden and scanner UI tests
core/
  src/foundation/            AST/parser/poly, numeric evaluator, LaTeX/localization
  src/algebra/linear_algebra/ symbolic matrices, decompositions, spectral methods
  src/analysis/              calculus, special functions, transforms
  src/differential_equations/ ODE, PDE, BVP/series, dynamical systems, workbenches
  src/geometry/              plane, solid, analytic, projective, differential
  src/discrete_mathematics/  exact engine + topic workbenches
  src/probability/           exact engine + probability workbenches
  src/statistics/            estimation, tests, multiple-regression workbenches
  src/visualization/plotting/ sampling, fields, surfaces, scenes, 3D meshes
  src/workbenches/           topic dispatcher and shared discrete/probability dispatch
  src/api/                   JSON C ABI entry point and response helpers
  src/README.md              domain map of the C++ tree
  calc_kernel/src/           calculator kernel on the same math branches + kernel runtime
  test/                      native C++ regression executables (sweep_cases.inc fixture only)
scanner/                     on-device recognizer, ink and camera code
python/                      SymPy oracle and cross-checks (test-only, never shipped)
docs/                        architecture, API and contracts; refactoring-plan.md maps the split
```

Flutter facades use `part`/`part of`, so private state, widget identity and
import paths are unchanged. In C++, sources are grouped under their
mathematical domain (`analysis/`, `differential_equations/`, `geometry/`,
`algebra/`, `discrete_mathematics/`, `probability/`, `statistics/`, ...) and
headers are included from the `core/src` root by full domain path. Public entry
files remain dispatch translation units and implementation lives in domain
`.cpp` files next to an `internal.hpp`; private symbols are confined to hidden
`*_detail` namespaces. CMake compiles each domain once into an OBJECT library
and links those objects into both the static and shared engine. No `.inc`
implementation fragments remain (the sweep test fixture is the single
exception, guarded by `scripts/audit/check_sources.sh`). When changing
behaviour, edit the domain translation unit that owns it; the tree is indexed
in `core/src/README.md`. The behavior-preserving split is recorded in
[`docs/refactoring-plan.md`](docs/refactoring-plan.md).

## Verification

The exact calculator is measured against SymPy, which is used only by the development scripts and never linked into the shipped library. A case passes only when the answer is exactly equivalent, or when the kernel honestly reports `closed_form = false` with a diagnostic code.

Current results:

- **158 / 158** kernel contract checks.
- **126 / 126** equations and inequalities.
- **133 / 133** limits (one oracle case is skipped).
- **100 / 100** indefinite and **35 / 35** definite integrals.
- **48 / 48** trigonometric equations.
- **277 / 277** tests through `ctest` with the ONNX recognizer enabled (276
  without it), **3 / 3** scanner tests, and **706** Flutter widget tests (13
  skipped).

Run the contract tests with `core/build/calc_kernel/calc_kernel_test`, or the full suite with `./scripts/common/run_tests.sh`. The detailed report is [reports/calc_kernel_accuracy.md](reports/calc_kernel_accuracy.md).

## License

Apache License 2.0. See [LICENSE](LICENSE).

Copyright 2026 Infinit Lab contributors.

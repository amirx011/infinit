<p align="center">
  <img src="docs/images/overview.png" alt="infinit: the dark desktop workbench with an exact solution and its steps, overlaid by a direction field on a phone, under the line Exact answers. Every step." width="100%">
</p>

<h1 align="center">infinit</h1>

<p align="center">
  <a href="https://amirx011.github.io/root-hub/#app-infinit"><img src="https://amirx011.github.io/root-hub/badge.svg" alt="Download on roothub"></a>
</p>

<p align="center">
  <a href="https://github.com/amirx011/infinit/releases/latest"><img src="https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20Android-0f172a?style=flat-square" alt="Linux, Windows and Android"></a>
  <img src="https://img.shields.io/badge/Flutter-3.47-02569B?logo=flutter&logoColor=white&style=flat-square" alt="Flutter 3.47">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square" alt="C++17">
  <img src="https://img.shields.io/badge/license-Apache%202.0-475569?style=flat-square" alt="Apache 2.0 license">
</p>

infinit is an offline desktop and mobile workbench for differential equations, calculus, linear algebra and a general exact calculator. A native C++17 engine solves each problem symbolically and shows the answer with its steps, graph and the check that puts the result back into the equation. There is no hidden numeric guess behind a symbolic answer: when no exact method fits, the app says so, and only non-linear second-order equations offer a clearly labelled RK4 approximation.

The same engine and Flutter interface run on Linux, Windows and Android in six languages (English, Persian, Spanish, French, German and Russian), with Persian switching the layout to right-to-left.

## What it does

- **Differential equations:** first-order separable, exact, linear, Bernoulli, homogeneous, integrating factor, Riccati, Clairaut, Lagrange and linear substitutions; higher-order constant-coefficient equations, direct integration and order reduction when `x` or `y` is missing. Every matching family is listed with its derivation, potential function or substitution; graphs include direction fields and solution curves (or sampled RK4 trajectories). Numerical, BVP and series workbenches cover Euler, Heun, RK4, Adams–Bashforth, stiff/event integrators, systems, DAEs, convergence studies, shooting, collocation, finite differences, Euler–Bernoulli beams, Sturm–Liouville, power/Frobenius/Bessel/Legendre series and Green's functions.
- **Calculus and exact analysis:** derivatives up to order 10, integrals through tables, substitution, parts, rational functions and trigonometric powers, Taylor/Maclaurin polynomials with Lagrange remainder, curve geometry, partial derivatives, gradients, Laplacian and directional derivatives. Also monotonicity, concavity, asymptotes, tangent/normal lines, extrema, related rates, mean-value theorems, L'Hôpital's rule, convergence tests with exact sums, Gruntz limits (including one-sided and oscillation detection), singularity-aware definite integrals, and exact geometric/p-series, polynomial, factorial and power sums/products.
- **Exact calculator and notebook:** simplify, expand, factor, partial fractions, roots, equations and inequalities (absolute values and rational functions), trigonometric image sets with `pi*k` families, matrices (Bareiss determinant, Gauss–Jordan inverse, rank, multiplication), combinatorics, probability and statistics. A form without a closed form returns `closed_form = false` and a stable diagnostic code instead of a rounded value. The Colab-style notebook runs one plain-text expression per cell, with `:=` definitions reaching later cells and `Ctrl+Enter` or **Run all**; a single `=` stays an equation, and stale answers are marked when a definition changes. Examples: `diff(x^2)` → `2*x`, `integral(x^5 + x^2*y)dx`, `lim(sin(x)/x, x->0)`, `taylor(sin(x), x, 0, 3)`, `solve(x^2 - 4 = 0)`, `dsolve(y' = x*y)`, `det([[1,2],[3,4]])` → `-2`, `binom_pmf(10, 5, 1/2)` → `63/256`. See [`docs/input/guide.md`](docs/input/guide.md) and [`docs/notebook/architecture.md`](docs/notebook/architecture.md).
- **Linear algebra:** 60 tools in eleven groups — matrices/elimination, vector spaces, orthogonality, eigenvalues, positive definite/SVD, numerical linear algebra, optimization/games, matrix arithmetic, dense numerical methods, sparse iterative solvers and advanced numerical methods (complex/Hermitian QR, Cholesky and eigenproblems; Schur, polar, QZ/generalized eigen and Jordan forms; LDLᵀ; preconditioned Krylov solvers/eigenpairs; randomized SVD; Tikhonov/TSVD; Sylvester/Riccati; matrix square root and logarithm) — each with a worked example and graph, matrix or numeric report. Advanced examples include `conj_transpose`, `hermitian_eigen`, `schur`, `polar`, `jordan`, `ldlt`, `tikhonov`, `sylvester` and `matrix_sqrt`.
- **Models, transforms and PDEs:** phase portraits, stability/bifurcation, Lotka–Volterra, SIR/SEIR, coupled oscillators, Laplace/Fourier transforms (IVPs, systems, periodic forcing), convolution, Euler/Heun/RK4/Adams–Bashforth, growth/decay, cooling, logistic growth, mixing, springs, circuits and free fall. PDE coverage includes transport, characteristics, classification, separation of variables, heat/wave/Laplace on a rectangle, finite-difference heat/wave/Poisson in 1D/2D, method of lines, Burgers/quasilinear equations and polar, annular, membrane and spherical domains.
- **Discrete mathematics, probability and statistics:** counting, Stirling/Bell numbers, partitions, CRT/modular inverses, primality and 64-bit factorisation, truth tables and Quine–McCluskey, graphs, probability families, Bayesian updating, descriptive statistics, regression, hypothesis tests, ANOVA, Markov chains, and recurrences with exact closed forms, Master theorem or Akra–Bazzi.
- **Geometry:** 41 topic workbench pages plus three interactive 3D engine pages (implicit surfaces, space curves and parametric surfaces) covering plane/triangle geometry, 3D vectors/lines/planes/spheres, conics, quadrics, curvature, Frenet frames, geodesics, projective geometry, Bézier curves, Delaunay/Voronoi, clipping, convex hull and mesh simplification.
- **Math scanner:** handwriting and photos are read on the device by one INT8 ONNX formula recognizer: grayscale decode, vision encoder, greedy LaTeX decoder, then deterministic LaTeX → Infinit syntax, `kind` and module fields (`core/src/foundation/presentation/latex_doc.cpp`). The handwriting board uses the same model, and an optional beam request offers whole-expression alternatives on the review screen. Nothing is uploaded and no image leaves the device; the runtime and weights ship offline, and every reading can be edited before solving.
- **Assistant:** enabled by default and can be switched off in Settings; when enabled it explains a solved result using the exact engine for calculations and a local model only for wording. No assistant model weights ship with the app: import a local `.gguf` file or download a chosen model from the 21-model curated catalogue or a Hugging Face repo/direct URL (SHA-256 checked; loaded on demand; text and files stay on the device). The optional native runtime (`libinfinit_llm.so` / `infinit_llm.dll`) is built from pinned llama.cpp/ggml `v1.2.0`; `INFINIT_ASSISTANT=0` omits it without changing the rest of the app.
- **Study library:** a standalone English library of 65 articles (key ideas, explanation, two worked examples, common mistakes) covers calculus, differential equations, transforms, series, systems, numerics, linear algebra and geometry; twelve articles carry interactive 3D figures with static SVG posters. Hosted at <https://amirx011.github.io/infinit-study/> from [`amirx011/infinit-study`](https://github.com/amirx011/infinit-study) and not bundled. The app opens it in the in-app browser on Android and falls back to the system browser on desktop without WebView; ten advanced linear-algebra topics also remain app workbenches with explanations, worked examples, primary references and CustomPaint diagrams. See [`docs/study/library.md`](docs/study/library.md).
- **Interface:** eight colour palettes (six dark, two light) set appearance, plus high-contrast mode, reduced motion and four text sizes. Four destinations — Home, Tools, Notebook and Library — adapt to a bottom navigation bar on compact phones (`<600 dp`), a rail on tablets (`600–1023`) and a collapsible sidebar on desktop (`≥1024`), with Settings/About in the header, sidebar and command palette (`Ctrl K`). On wide desktops (`≥900 dp` workbench body) the workbench splits 52/48 beside a pinned graph pane; phones stack into one column. There is no hamburger drawer and no first-run modal. Preferences stay on the device; the math engine, notebook and scanner need no network, while the study library opens from GitHub Pages on demand.

## Limitations

- **Exact, not approximate.** An integral with no elementary antiderivative stays as an exact `Integral(...)` node with `closed_form = false`; it is never replaced by a decimal.
- **Unsupported forms fail explicitly.** A first-order equation outside the supported families returns `ode.f16` with the forms tried; an unsupported higher-order form returns `ode.f14`; calculator forms without a closed form return a stable diagnostic code. Unsupported functions return `unknown_function`.
- **Numerical fallback is limited.** Only non-linear second-order equations get the labelled RK4 path, with `numeric_only = true`; every other failed equation stays unsolved.
- **Parser limits.** Expression depth is 200; implicit multiplication is accepted (`2x` means `2*x`). Advanced complex matrices are accepted up to 80×80 with `i` or `j`, real dense workbench input up to 200×200, and sparse input up to 20,000 rows/columns and 400,000 nonzeros; iterative solvers report a diagnostic instead of an inexact answer at their step limit.
- **Scanner accuracy.** The recognizer is a small INT8 model, strongest on clear printed formulas and the handwriting board; it does not claim 90–100% on arbitrary handwritten pages. Readings are shown for confirmation and can be edited or retyped.
- **Translations.** All six shipping catalogues (`en`, `fa`, `de`, `es`, `fr`, `ru`) are complete and carry identical keys/placeholders; English is the source and Persian is locked. Missing-key fallback remains for safety, and the policy is in [`docs/i18n/README.md`](docs/i18n/README.md).

## Install

Download the files for your platform from the [latest release](https://github.com/amirx011/infinit/releases/latest). Linux packages from the same build: `tar xzf infinit-<version>-linux-x64.tar.gz` (portable folder), `sudo apt install ./infinit_<version>_amd64.deb`, `sudo dnf install infinit-<version>-1.x86_64.rpm`, or `chmod +x infinit-<version>-x86_64.AppImage && ./infinit-<version>-x86_64.AppImage`. The tarball bundles ONNX Runtime, recognizer weights and `libinfinit_llm.so` (no assistant model weights) and needs only GTK 3 (`sudo apt install libgtk-3-0` or `sudo dnf install gtk3`). Desktop builds have no in-app camera, so scan from a photo or the handwriting board. `.deb`/RPM add `/usr/bin/infinit`, a menu entry and desktop icon; AppImage is one self-contained file. `./scripts/linux/install_linux.sh infinit-<version>-linux-x64.tar.gz` installs the tarball without root; `uninstall_linux.sh --purge` removes it and saved settings.

**Windows:** run `infinit-<version>-Setup.exe` (no admin rights; Start menu and optional desktop shortcuts), or unpack `infinit-<version>-windows-portable.zip` next to `odecore.dll` and the shipped runtime DLLs (`onnxruntime.dll` when included, `infinit_llm.dll` for the assistant). Settings live in `%APPDATA%\infinit\settings.json`. The published Windows build does not include the recognizer yet: scanner entry points report that the reader is unavailable; build with `$env:INFINIT_RECOGNIZER = '1'` to include it.

**Android:** open `infinit-<version>-android.apk`, or use `adb install -r infinit-<version>-android.apk`. The universal 64-bit build bundles the native engine, ONNX Runtime, recognizer and optional assistant runtime for ARM64 and x86_64; smaller per-architecture files are `infinit-<version>-android-arm64-v8a.apk` (phones/tablets) and `infinit-<version>-android-x86_64.apk` (emulators/Chromebooks). Requires Android 7.0+; no 32-bit ARM build (the engine needs 128-bit integers).

## Build from source

Requires Flutter 3.47.8+ / Dart 3.13.7+, CMake 3.16+, a C++17 compiler, and `clang`, `ninja`, `pkg-config` and GTK 3 development files on Linux; Android builds need the SDK and NDK; Windows needs Visual Studio 2022 C++ tools and Inno Setup. Python tests use `sympy` and `pytest`.

```bash
./scripts/linux/build_linux.sh
INFINIT_NEURAL_REVIEW=1 ./scripts/linux/build_linux.sh
./scripts/android/build_android.sh
./scripts/android/build_android_apks.sh
powershell -File scripts\windows\build_windows.ps1
scripts/common/fetch_scanner_model.sh                 # verified INT8 pair, ~31 MB
./scripts/common/run_tests.sh                         # full test suite
```

`INFINIT_RECOGNIZER=1` (default on Android/Linux) fetches ONNX Runtime, stages the weights and builds the engine against it; `INFINIT_NEURAL_REVIEW=1` adds beam alternatives; `INFINIT_RECOGNIZER=0` omits the recognizer. Windows keeps the recognizer opt-in (`$env:INFINIT_RECOGNIZER = '1'`). All three platforms include the optional assistant runtime by default (`INFINIT_ASSISTANT=0` omits it). Linux sysroot helper: `./scripts/linux/setup_gtk_sysroot.sh`. Android release APKs are signed with `app/android/infinit-release.jks` via `app/android/key.properties` (both git-ignored); `scripts/android/verify_apk_signature.sh` checks the result.

## Project structure

```text
app/lib/
  main.dart                  entry point and bootstrap
  app/shell/                 InfinitApp, HomeScreen, page factory, shortcuts, assistant wiring,
                             navigation, command palette, header, home, status bar, viewport
  src/app_version.dart       generated from app/pubspec.yaml
  src/shared/                models, catalog, widgets, charts, editor, i18n, UI tokens, workbenches
  src/engine/native_engine.dart  FFI/isolate bridge to the native engine and calculator kernel
  src/domains/               calculus, differential_equations, linear_algebra, geometry
  src/features/              scanner, study, notebook, saved, settings, about, assistant
  test/                      widget, golden and scanner UI tests
assistant/                   optional llama.cpp/ggml reasoning runtime (CMake + tests)
core/src/                    C++17 engine: foundation, algebra/linear_algebra, analysis,
                             differential_equations, geometry, discrete_mathematics,
                             probability, statistics, visualization, workbenches, api
core/calc_kernel/src/        calculator kernel on the same math branches + runtime
core/test/                   native regression executables (sweep_cases.inc fixture only)
scanner/                     on-device recognizer and ink pipeline
python/                      SymPy oracle and cross-checks (test-only, never shipped)
docs/                        API, contracts, guides and architecture notes
```

Flutter facades use `part`/`part of`, keeping private state, widget identity and import paths unchanged. C++ sources are grouped under mathematical domains and included from the `core/src` root; implementation lives in domain `.cpp` files next to `internal.hpp`, private symbols stay in hidden `*_detail` namespaces, and CMake compiles each domain once into an OBJECT library linked into both the static and shared engine. No `.inc` implementation fragments remain (the sweep fixture is the single guard-checked exception). See `core/src/README.md`.

## Verification

The exact calculator is measured against SymPy, used only by development scripts and never linked into the shipped library; a case passes only when the answer is exactly equivalent or the kernel reports `closed_form = false` with a diagnostic code. Run `./scripts/common/run_tests.sh` for the full suite and measured counts, or `core/build/calc_kernel/calc_kernel_test` for contract tests. The test suites print the measured results.

## License

Apache License 2.0. See [LICENSE](LICENSE).

Copyright 2026 infinit contributors.

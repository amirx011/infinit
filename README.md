<p align="center">
  <img src="docs/images/overview.png" alt="Infinit Lab on the desktop: the equation workbench on the right and the solved answer, its method badges and the solution path on the left" width="100%">
</p>

<h1 align="center">Infinit Lab</h1>

<p align="center">
  <a href="https://github.com/amirx011/infinit/releases/latest"><img src="https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20Android-0f172a?style=flat-square" alt="Linux, Windows and Android"></a>
  <img src="https://img.shields.io/badge/Flutter-3.47-02569B?logo=flutter&logoColor=white&style=flat-square" alt="Flutter 3.47">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square" alt="C++17">
  <img src="https://img.shields.io/badge/license-Apache%202.0-475569?style=flat-square" alt="Apache 2.0 license">
</p>

Infinit Lab is a desktop and mobile workbench for differential equations, calculus and linear algebra. It solves a problem symbolically in a native C++17 engine, then shows the answer together with its graph and the steps that produced it: the family it recognised, the substitution it used, and the check that puts the result back into the equation. There is no hidden numeric guess behind a symbolic answer; when no exact method fits, the app says so, and for non-linear second-order equations it offers a clearly labelled RK4 approximation instead.

The same engine and the same interface run on Linux, Windows and Android.

<p align="center">
  <img src="docs/images/answer.png" alt="A first-order linear equation on Android: the exact answer, the method badges, the copy and save actions, and the Steps/Graph switch" width="250">
  <img src="docs/images/scan.png" alt="Scan review on Android: the photo with its symbol boxes, the recognised equation and the alternative readings, each with a check mark" width="250">
  <img src="docs/images/ink.png" alt="The handwriting board on Android: the formula x squared plus one written in ink, with the symbol palette below" width="250">
</p>

<p align="center"><sub>The answer with its method and steps · review what the scanner read · write on the board</sub></p>

## What it does

### Differential equations

- **First order:** separable, exact, first-order linear, Bernoulli, homogeneous, integrating factor, Riccati, Clairaut, Lagrange, and equations solved by a linear substitution.
- **Higher order:** constant-coefficient equations of second and higher order, direct integration, and order reduction for equations missing `x` or `y`.
- **Every family, not just the first match:** each family the equation belongs to is listed with its derivation, potential function and substitution.
- **Direction field:** after a solve, the graph tab plots the slope field and a family of solution curves; higher-order equations get sampled RK4 trajectories instead.

<p align="center"><img src="docs/images/graph.png" alt="The graph tab on Android: a slope field with five solution curves, each marked at its starting point, over the range minus five to five" width="280"></p>

### Calculus

- **Derivatives:** up to order 10, with the rules shown step by step.
- **Integrals:** indefinite integrals through tables, substitution, integration by parts, rational functions and trigonometric powers.
- **Series:** Taylor and Maclaurin polynomials with the Lagrange remainder.
- **Geometry of a curve:** area between curves, volumes of revolution, and arc length.
- **Multivariable:** partial derivatives, gradients, the Laplacian and directional derivatives.

### Applications and series

Monotonicity, concavity, inflection points and asymptotes; tangent and normal lines; extrema on a closed interval; related rates; the mean value theorems; L'Hôpital's rule; convergence tests with exact sums where a closed form exists.

### Linear algebra

A standalone section with **30 workbenches in six groups**, each with a worked example and a graph or matrix output:

| Group | Workbenches |
|---|---|
| Matrices | rank, exact determinant, inverse, LU |
| Vector spaces | span, independence, basis, coordinates, change of basis, subspaces, the graph of a matrix |
| Orthogonality | projection, Gram–Schmidt, QR, least squares, orthogonal complement, the discrete Fourier transform |
| Eigenvalues | diagonalisation, matrix powers, similar matrices, the matrix exponential, the spectral theorem |
| Positive definite | positive-definite tests and the SVD |
| Numerical and optimisation | norms and conditioning, power iteration, the QR algorithm, iterative linear solvers, linear programming, 2×2 matrix games |

Six articles cover fields, vector spaces, linear transformations, determinants, rational and Jordan forms, and inner-product spaces.

### Workbenches for models and transforms

Linear systems and phase portraits, critical points and stability, Lotka–Volterra, Laplace and inverse Laplace transforms, discontinuous forcing and impulses, convolution, Fourier series and transform, Euler, Heun, RK4 and Adams–Bashforth methods with error and convergence, growth and decay, Newton cooling, logistic growth, mixing, spring-mass systems, damped oscillation, circuits, free fall. A partial-differential-equations group covers transport, characteristics, classification, separation of variables, and the heat, wave and Laplace equations on a rectangle.

### Geometry

Wronskians, envelopes, and orthogonal and oblique trajectories.

### Math scanner

Handwriting is read on the device by the built-in template scanner, which also powers per-symbol correction; a small neural recognizer (`libmathrecog`, ONNX Runtime, CPU only) handles photos the templates cannot read and returns whole-expression alternatives. The int8 model (31 MB, MIT) travels inside every build, so scanning works offline from the first launch.

Measured on the handwriting slice, the model is right exactly 15.3% of the time, which is why the templates stay in front. Printed formulas are read at 83%. Every reading shows what it read and can be corrected before solving; nothing is uploaded and no image leaves the device. Settings → Models can install, activate, benchmark or import another package on desktop. Details: `docs/recognizer.md`.

### Study library

Nineteen self-contained articles with key ideas, the full explanation, two worked examples and a list of common mistakes. Each article links to the workbench that puts the method to use.

### Interface

Dark, light and system themes with six accent palettes, high-contrast mode, reduced motion and four text sizes. Twelve languages, with Persian and Arabic switching the whole layout to right-to-left. On desktop the header carries a command palette (`Ctrl K`) and a side-by-side workbench that can be resized; on phones the same workbench stacks into one column. Keyboard shortcuts, a spreadsheet-style matrix editor and touch-first controls share the same screens.

Navigation lives in the header and the hamburger drawer: **Lab**, **All modules**, **Study library**, **History**, **Search**, **Settings** and **About**, followed by quick links to the main areas. There is no bottom dock, no permanent sidebar and no first-run tour. Everything is offline: preferences stay on the device and nothing is sent anywhere.

## Limitations

- **Exact, not approximate.** An integral with no elementary antiderivative stays as an exact `Integral(...)` node with `closed_form = false`; it is not replaced by a decimal.
- **Unsupported forms fail explicitly.** A first-order equation outside the supported families returns `ode.f16` with the list of forms that were tried; a higher-order form outside the linear, direct-integration and missing-variable classes returns `ode.f14`. The engine does not guess.
- **Numerical fallback is limited.** Only non-linear second-order equations get the labelled RK4 path, with `numeric_only = true`; every other failed equation stays unsolved rather than switching silently to numbers.
- **Parser limits.** The expression parser has a depth limit (200). Implicit multiplication is accepted (`2x` means `2*x`); unsupported functions return `unknown_function`.
- **Scanner accuracy.** The template scanner is the default reader because the bundled neural model measures 15.3% exact on handwriting (18% on a plainer set, 20.2% in its top three). Printed formulas are read at 83%. A wrong reading is shown for confirmation and can be edited; see `mathrecog_research/reports/BELOW_TARGET.md`.
- **Translations.** English and Persian are hand-written; the other ten catalogues still fall back to English for the keys listed in `reports/i18n_gaps.md`.

## Install

Download the files for your platform from the [latest release](https://github.com/amirx011/infinit/releases/latest).

### Linux

Three packages are published, all with the same build.

```bash
tar xzf infinit-lab-<version>-linux-x64.tar.gz   # portable folder
sudo dnf install infinit-lab-<version>-1.x86_64.rpm   # Fedora, RHEL, openSUSE
chmod +x infinit-lab-<version>-x86_64.AppImage && ./infinit-lab-<version>-x86_64.AppImage
```

The tarball is self-contained apart from the GTK 3 runtime. The RPM adds `/usr/bin/infinit`, a menu entry and a desktop icon, so it can be started from the application menu. The AppImage is a single file that needs no installation.

Install the runtime once if it is missing: `sudo apt install libgtk-3-0` on Debian or Ubuntu, `sudo dnf install gtk3` on Fedora.

To put the tarball on your `PATH` with a menu entry, without root:

```bash
./scripts/install_linux.sh infinit-lab-<version>-linux-x64.tar.gz
```

This writes `~/.local/bin/infinit` and an **Infinit Lab** entry. Remove it with `./scripts/uninstall_linux.sh`; add `--purge` to delete the saved settings too.

### Windows

Run `InfinitLab-<version>-Setup.exe` and follow the wizard. It does not need administrator rights and adds Start menu and optional desktop shortcuts.

The portable zip needs no installation: unpack it anywhere and keep `odecore.dll`, `mathrecog.dll` and `onnxruntime.dll` next to `infinit.exe`. Settings live in `%APPDATA%\infinit\settings.json`.

### Android

Open `infinit-lab-<version>-android.apk` on the phone and allow the installation when the file manager asks. It is a universal build: the native engine, the recognizer and ONNX Runtime for 64-bit ARM, 32-bit ARM and x86_64 travel inside, so the same file installs on phones, tablets, Chromebooks and emulators. That makes the universal file about 230 MB; the per-architecture files below are the smaller choice. With a connected device:

```bash
adb install -r infinit-lab-<version>-android.apk
```

There is also one file per phone architecture, for a smaller download:

| File | Device |
|---|---|
| `infinit-lab-<version>-android-arm64-v8a.apk` | Current phones and tablets |
| `infinit-lab-<version>-android-armeabi-v7a.apk` | Older 32-bit phones |
| `infinit-lab-<version>-android-x86_64.apk` | Emulators and Chromebooks |

Android 7.0 or newer.

## Build from source

You need Flutter 3.47.8 or newer with Dart 3.13.7 or newer, CMake 3.16 or newer, and a C++17 compiler. Linux desktop builds also need `clang`, `ninja`, `pkg-config` and the GTK 3 development files; Android builds need the Android SDK and NDK; Windows builds need Visual Studio 2022 C++ tools and Inno Setup. The Python tests use `sympy` and `pytest`.

```bash
./scripts/build_linux.sh          # Linux bundle
./scripts/build_android.sh        # universal Android APK
powershell -File scripts\build_windows.ps1   # Windows app and installer
```

Linux needs a local GTK sysroot when the distribution ships only the runtime: `./scripts/setup_gtk_sysroot.sh` builds one without root access. Android release APKs are signed with `app/android/infinit-release.jks` through `app/android/key.properties`; both files are ignored by Git, and `scripts/verify_apk_signature.sh` checks the result.

Run the whole test suite with `./scripts/run_tests.sh`. The store screenshots are regenerated from the real widget tree:

```bash
cd app && INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
python3 scripts/make_store_assets.py
```

## License

Apache License 2.0. See [LICENSE](LICENSE).

Copyright 2026 Infinit Lab contributors.

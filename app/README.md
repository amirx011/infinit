# Infinit Lab: Flutter app

The interface for the native `libodecore` engine. It ships in six languages, handles right-to-left layouts, and runs on Linux, Android and Windows.

- `lib/main.dart`: app shell, routing and keyboard shortcuts
- `lib/app/`: header, drawer and navigation tree, home page, command palette and status bar
- `lib/src/pages/`: one page per tool, plus the Colab-style notebook and the study browser
- `lib/src/pages/notebook_page.dart` is the cell notebook: `diff(x^2)`,
  `integral(x^5 + x^2*y)dx`, matrices, probability and `dsolve(...)` all run
  through the general calculator kernel
- `lib/src/native_engine.dart`: FFI bridge to the differential-equation core and the general calculator kernel, including the notebook's session environment
- `lib/src/settings_store.dart`: JSON settings on Linux and Windows, platform channel storage on Android
- `lib/src/study_site.dart`, `lib/src/pages/study_browser_page.dart`: the version-stamped offline site, its loopback server and the in-app WebView
- `lib/src/theme.dart`, `widgets.dart`, `models.dart`, `l10n.dart`: shared UI, data models and strings

The default theme is dark and the default language is English. Mathematical content always renders left-to-right, independent of the interface direction.

## Notebook

A new notebook opens with one empty cell; nothing is preloaded. Each cell takes
one plain-text expression and runs on demand with its button, `Ctrl+Enter` or
**Run all**. `f(x) := ...` and `a := 2` define names for the cells below; a
single `=` is an equation and is solved.

The accepted syntax is documented in the root [`../README.md`](../README.md#notebook).
The short list is `diff`, `integral` (with an optional trailing `dx`), `lim`,
`taylor`, `solve`, `det`/`inverse`/`rank`/`rref`/`eigenvalues`, the discrete and
probability actions (`comb`, `isprime`, `prime_factor`, `binom_pmf`, `bayes`,
`linreg`, ...) and `dsolve`.

## Build and test

From the repository root:

```bash
./scripts/linux/build_linux.sh
./scripts/android/build_android.sh
./scripts/common/run_tests.sh
```

On Windows:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\windows\build_windows.ps1
```

Or inside this directory:

```bash
flutter pub get --offline
flutter analyze
flutter test
flutter build linux --release
flutter build apk --release
flutter build windows --release
```

The native library must be in the Linux bundle, in `app/android/app/src/main/jniLibs/` for Android, or next to `infinit.exe` for Windows. Override its path with `INFINIT_LIB`. ONNX Runtime has to be on the loader path when the recognizer is enabled; `scripts/common/run_tests.sh` sets it.

Full documentation: [`../README.md`](../README.md)

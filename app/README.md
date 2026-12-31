# infinit: Flutter app

The interface for the native `libodecore` engine. It ships in six languages, handles right-to-left layouts, and runs on Linux, Android and Windows. The math assistant is enabled by default (it can be switched off in Settings) and loads a user-chosen local GGUF model through `libinfinit_llm.so` / `infinit_llm.dll`.

- `lib/main.dart`: entry point and bootstrap
- `lib/app/shell/`: `infinit_app.dart` (app shell), `home_screen.dart` (shell state and navigation tree), `home.dart` (Quick Solve home), `navigation/` (shell destinations, Tools hub, Library and page ids), `page_factory.dart` (routing), `shortcuts_dialog.dart` (keyboard shortcuts), `assistant_scanner_wiring.dart` (assistant and scanner wiring), plus `header.dart`, `command_palette.dart`, `status_bar.dart`, `app_state.dart` and `desktop_viewport.dart`
- `lib/src/app_version.dart`: generated app version constants from `pubspec.yaml`
- `lib/src/engine/native_engine.dart`: FFI/isolate bridge to the native engine and calculator kernel
- `lib/src/shared/`: `catalog/`, `charts/`, `editor/`, `i18n/`, `models/`, `ui/`, `ux/`, `widgets/` and `workbenches/`
- `lib/src/domains/`: `calculus/`, `differential_equations/`, `geometry/` and `linear_algebra/`, each with its own pages, data and widgets
- `lib/src/features/`:
  - `scanner/`: `engine/scanner_engine.dart` stages the model and runs reads in an isolate; `flow/` holds the source sheet, crop, review and alternatives; `camera/`, `board/`, `capture/`, `lab/`, `matrix/`, `model/`, `processing/` and `recognition/` hold the rest of the scanner UI and helpers
  - `study/`: `study_site.dart` (hosted GitHub Pages URL and browser launcher), `pages/study_browser_page.dart`, `pages/curriculum_article_page.dart`, data and widgets
  - `notebook/`: `pages/notebook_page.dart`, `model/`, `controller/`, `data/` and widgets
  - `assistant/`: `pages/assistant_page.dart`, `pages/model_manager_page.dart`, `catalog/`, `data/`, `harness/`, `orchestrator/` and widgets
  - `saved/`, `settings/` (`settings_store.dart`, `pages/settings_page.dart`) and `about/` (`pages/about_page.dart`, `pages/licenses_page.dart`)

The shell has four destinations — Home, Tools, Notebook and Library — rendered as
a bottom navigation bar on compact phones (`<600 dp`), a rail on tablets
(`600–1023 dp`) and a collapsible sidebar on desktop (`≥1024 dp`). Settings and
About are reachable from the header, sidebar and command palette (`Ctrl+K`).
There is no hamburger drawer, bottom dock or first-run tour.

The default theme is dark and the default language is English. Mathematical content always renders left-to-right, independent of the interface direction.

## Notebook

A new notebook opens with one empty cell; nothing is preloaded. Each cell takes
one plain-text expression and runs on demand with its button, `Ctrl+Enter` or
**Run all**. `f(x) := ...` and `a := 2` define names for the cells below; a
single `=` is an equation and is solved.

The accepted syntax and architecture are documented in
[`docs/notebook/architecture.md`](../docs/notebook/architecture.md).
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

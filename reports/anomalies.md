# Anomalies

| ID | Category | Severity | Where | Evidence | Fix | Status |
|---|---|---|---|---|---|---|
| AN-001 | A — single source of truth | High | `app/lib/main.dart`, `app/lib/src/pages/settings_page.dart` | Settings showed `v1.0.0` while `app/pubspec.yaml` says `1.0.7+107`: `_version = _engine!.version` came from `ode_core_version()`, the **engine** version | app version generated from `pubspec.yaml` into `app/lib/src/app_version.dart` (`scripts/gen_app_version.sh`); Settings/About/licence page/diagnostics/side-nav now show the app version; the engine version is shown separately as "Engine version" | Fixed, test `app/test/version_source_test.dart`, guard `scripts/audit/check_versions.sh` |
| AN-002 | F/L — build hygiene, toolchain drift | Medium | `scripts/run_tests.sh`, whole `app/` | `flutter analyze` exits 1 on 70 info-level `deprecated_member_use` notices (Flutter 3.50 deprecates `package:flutter/material.dart`); the replacement `package:material_ui` is not shipped in 3.50.0, so the migration is impossible today; because of `&&` the widget tests never ran in `run_tests.sh` | analyze now runs with `--no-fatal-infos` and a guard fails on any `warning •` or `error •`; the SDK version is recorded in `reports/baseline.md` | Fixed (info notices remain, tracked) |
| AN-003 | E — documentation drift | Low | `docs/android-emulator.md:42`, `scripts/install_linux.sh:5,70`, `scripts/verify_apk_signature.sh:4` | Example file names said `infinit-lab-1.0.0-...` while the app is 1.0.7 | examples updated to 1.0.7; `check_versions.sh` now fails if any `infinit-lab-<version>-` example drifts from `pubspec.yaml` | Fixed |
| AN-004 | A — single source of truth | Medium | `scripts/bump_version.py` | bumped `pubspec.yaml` only; the version shown in the UI would have gone stale on the next bump (same family as AN-001) | the script now regenerates `app/lib/src/app_version.dart` after writing | Fixed |
| AN-005 | L — dependency hygiene | Low | `app/pubspec.yaml` | `cupertino_icons: ^1.0.8` declared but never used (0 references to `CupertinoIcons`, 0 imports) | removed; `flutter pub get` and the widget tests still pass | Fixed |
| AN-006 | I — accessibility / plan gap | Medium | `app/lib/src/app_state.dart`, `HUMAN_CHECK_UX.md` | `kTextScaleOptions = [0.9, 1.0, 1.12, 1.25]`: the in-app menu cannot exceed 125%, while `ANOMALY_AUDIT_PLAN.md` §6.4 and `UIUX_REDESIGN_PLAN.md` §10 ask for 150% and 200% | the 200% system-text check exists in `app/test/a11y_test.dart` (three screens plus the whole Settings page) and passes; adding 1.5/1.75/2.0 to the in-app menu needs new labels in twelve catalogues and per-screen layout work, so it stays a documented follow-up; task 4 of `HUMAN_CHECK_UX.md` now tests the 125% option instead of claiming a 200% option that does not exist | Open, deferred (checklist corrected) |
| AN-007 | L — dependency hygiene | Low | `app/pubspec.yaml` | `image` 4.3.0, 4.13.1 available (`reports/pub_outdated.log`); the other direct dependencies are current | not upgraded: the only consumer is the classical scanner that is being replaced | Open, logged |
| AN-008 | E — documentation drift | Medium | `reports/i18n_gaps.md` | claimed every catalogue carried the same keys and only 40 strings were English; measured: 152 keys absent from each of the ten fallback catalogues and 25,424 older sentences still in English | report rewritten with a measured table and the per-language baseline `i18n_english_fallback_baseline.txt`; the guard fails when the count grows | Fixed, `reports/i18n_audit.md`, `python/tests/test_i18n_guard.py` |
| AN-009 | L — test and guard drift | Medium | `python/tests/test_i18n_guard.py`, `i18n_leak_allowlist.txt` | treated `fa.json` as the source and failed on the accepted 152-key gap; counted Persian assertions in `app/test` as leaks; allowlist entry `src/l10n.dart` no longer matched `app/lib/src/l10n.dart` | `en.json` is the source; documented gaps are allowed, tests/tools are outside the scan, empty values and placeholders are checked, English-prose count is shrink-only | Fixed, 6 tests pass |
| AN-010 | L — localisation | Low | `core/src/latex_conv.cpp`, `core/src/api.cpp` | `mode:"latex"` returns `malformed: unexpected token` in both languages | internal diagnostic only; the app shows `error.bad_latex` from the catalogue and the recogniser drops the candidate by code | Open by design, documented |
| AN-011 | A — contract drift | Medium | `core/src/api.cpp`, `docs/api.md` | every ODE response carried `"variable": ""`, while `docs/api.md` documents it as the independent variable; `solveODE` works on `opt.x` but never copies it back | the API handler fills `variable` from `opt.x`; C ABI test asserts `"variable":"x"` | Fixed |
| AN-012 | E — documentation drift | High | `docs/api.md` | the response sample was not a real response (`method:""` for a separable equation, `type_fa`/`type_en` filled, no `error_code`), the error section described Persian prose in `error`, and `field` was documented with the solution envelope although it returns `rhs/slopes/curves` only | sample regenerated from the engine; error envelope and `error.<code>` table rewritten; `field` documented with its own schema; `python/audit/check_docs.py` executes every documented request | Fixed |
| AN-013 | E — documentation drift | High | `README.md`, `docs/architecture.md` | described the removed 236-template scanner and said "No machine learning"; the shipped scan flow is the neural `libmathrecog` with the classical bank only for correction; README also promised an RK4 fallback for every failed equation although only non-linear second order has one | scanner paragraphs rewritten; `## Limitations` added and probed; `check_docs.py` fails on the old phrases | Fixed |
| AN-014 | F — packaging | High | `scripts/build_linux.sh`, `scripts/build_android.sh`, `scripts/build_windows.ps1` | no build script stages `libmathrecog` or a model directory into the bundle/APK, so a release artifact cannot scan even though the UI exposes the scanner | not fixed here: release is deferred (B-001/B-002) and the model backend is still a preview; recorded for the packaging phase, README now says the recogniser is provisioned at build time | Open, deferred |
| AN-015 | A — contract drift | Low | `core/src/api.cpp`, `docs/api.md` | `type_fa`/`type_en` are documented as the display names but `typeNameFa`/`typeNameEn` return empty for every id, so both fields are always `""`; the app resolves `ui.type.<id>` itself | fields kept for backward compatibility and documented as deprecated; `check_contract.py` still type-checks them | Fixed (documented) |
| AN-016 | A — artifact drift | Low | `release/infinit-lab-1.0.6-android-fa.apk` | a local, git-ignored APK is labelled 1.0.6 while `pubspec.yaml` is 1.0.7+107 | deleted during the 1.0.8 release cleanup; every file left in `release/` is 1.0.8, and `check_artifacts.sh` still fails on any artifact whose version differs from `pubspec.yaml` | Closed (1.0.8 cleanup) |
| AN-017 | F/L — toolchain and test drift | Medium | `app/test/goldens/matrix/*.png`, `.github/workflows/ci.yml`, `scripts/run_tests.sh` | eight RTL home goldens (Arabic and Persian, desktop and tablet, light and dark) were generated with Flutter 3.50.0, while CI and `run_tests.sh` pin 3.47.8; the two SDKs shape the same Arabic/Persian text about 0.1% differently, so the CI golden step failed | the eight images were regenerated with the pinned 3.47.8; `run_tests.sh` already defaults to that SDK, and the golden root-cause note now names the authority version | Fixed |

## Root cause of the reported bug (AN-001)

`HomeScreenState.initState` did:

```dart
_engine = NativeEngine.instance;
_version = _engine!.version;   // -> ode_core_version() == "1.0.0"
```

and passed that string to `SettingsPage`, the side-nav footer, the licence page
and the diagnostics text. The app version was never read anywhere: `pubspec.yaml`
is only used by the Flutter tool to fill the platform metadata (Android
`versionName`, Windows resource, package file names). So the screen was not
"cached" or "stale" — it displayed a different fact with the same label.

## Fix shape

- `app/pubspec.yaml` stays the only source of the app version.
- `scripts/gen_app_version.sh` writes `app/lib/src/app_version.dart`
  (`kAppVersion`, `kAppBuildNumber`, `kAppVersionLabel`), committed so builds
  and tests work without running a generator first.
- `scripts/audit/check_versions.sh` fails when the generated copy, the release
  file names in docs/scripts, or a hard-coded version string in Dart drift from
  `pubspec.yaml`; it also checks that the engine version agrees between
  `core/CMakeLists.txt` and `core/src/api.cpp` (the engine keeps its own
  version, labelled "Engine version" in the UI).
- `app/test/version_source_test.dart` reads `pubspec.yaml` and asserts both the
  generated constants and the rendered Settings screen.
| AN-018 | F — build portability | High | `core/src/expr.hpp` | the armeabi-v7a Android build failed: `productOfRationals` used `operator*` before its declaration, which compiles only on targets with `__int128` and only failed on 32-bit ARM | moved a declaration above the function; the full three-ABI APK build now succeeds (1.0.8) | Fixed, verified by `scripts/build_android.sh` |
| AN-019 | F — build portability | High | `core/src/expr.hpp`, `core/src/linalg.cpp` | the v1.0.8 Windows job failed: the no-`__int128` branch of `Rational::fromDouble` called GCC builtins that MSVC does not have, and `linalg.cpp` used the POSIX-only `M_PI`; neither path is compiled by the Linux or Android builds | the range check now uses integer division and `linalg.cpp` uses `std::acos(-1.0)`; a clang build with `-U__SIZEOF_INT128__` compiles, and the tag was re-run to verify on MSVC | Fixed, verified on MSVC: run 46468684399 built the Windows installer |

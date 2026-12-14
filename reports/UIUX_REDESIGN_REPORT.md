# UI/UX redesign — final report

Scope: `UIUX_REDESIGN_PLAN.md`, phases 0 to 8, on branch `feat/ui-redesign`.
Nothing had been pushed or released when this audit was written; Part III
records the 1.0.8 release that followed. The release gap of the bug-hunt work
(`BLOCKERS.md` B-001/B-002, AN-014) was closed in 1.0.9; Part IV records how.

The short version: the app still runs on Flutter with the same state
management, the same engine and the same capabilities, but every screen now
has a navigation model that scales to 154 pages, a shared design system, a
result screen that explains itself, keyboard support on desktop, and an
interface that passes automated contrast, tap-target, text-scale, locale and
golden-layout checks.

> **Correction (2026-12-06, AN-029).** The “200% text” claim in phase 7 and in
> §7 below was not what the shell rendered at the time. `MaterialApp.builder`
> replaces the platform text scaler with `TextScaler.linear(settings.textScale)`
> and `setTextScale` then clamped that value to `kTextScaleOptions.last = 1.25`;
> a probe under a 200% system font measured an effective 1.25. The a11y test
> was corrected to assert the real ceiling.
>
> **Update (same day, D-081).** The ceiling has since been raised to 200%:
> `kTextScaleOptions = [0.9, 1.0, 1.12, 1.25, 1.5, 2.0]`, and the permanent
> six-catalogue matrix now runs every key screen at 1.25, 1.5 and 2.0. The
> original 234 errors at 2.0 (228 matrix selectors, 6 settings `RangeError`s)
> are fixed in BUG-036. The phase-7 sentence is accurate as a description of
> the phase-7 state, and whole-shell 200% support is now measured rather than
> claimed. See `reports/anomalies.md` AN-029/AN-036 and
> `reports/DECISIONS.md` D-080/D-081.

## 1. What changed, phase by phase

| Phase | Commit | What the reader gets |
| --- | --- | --- |
| 0 — audit | `4608167` | `reports/ux_audit.md`: 14 findings, ranked, with 13 before screenshots. Three real overflows found and fixed as part of the audit. |
| 1 — navigation | `c634aed` | A searchable module directory covering all 154 pages exactly once and a "Browse all modules" card on Home; the phone bottom dock added here was removed in 1.0.9 (Part IV). |
| 2 — design system | `31027d3` | Design tokens (`app/lib/src/design.dart`), six shared components (`MethodBadge`, `VerifiedBadge`, `StepCard`, `EmptyState`, `LoadingSkeleton`, `ErrorBanner`), a Linux golden, and `docs/ui_design_system.md` with two screens rebuilt on it. |
| 4 — results | `9e1722d` | The answer names its method and why it was chosen, steps open one at a time or all at once, copy / copy-as-LaTeX / share / save / edit, one shell-level cancel, distinct timeout and failure messages, plot retry. |
| 5 — settings and About | `208247b` | Recognition settings group, About with app and engine versions from one source, and a model-manager preview compiled out unless asked for. |
| 6 — desktop | `5035011` | `TwoPaneWorkbench`: input left, answer right above 940 dp, draggable and keyboard-operable divider, per-workbench split, Ctrl+Enter / Ctrl+E / Ctrl+Shift+Backspace. |
| 7 — access, language, first run | `c28deed` | Spoken alternatives for formulas, WCAG-checked colours, 200% text, i18n parity against an explicit gap list, pseudo-localization, Persian numerals, mirrored directional icons, ≤250 ms motion, a first-run card dialog (removed in 1.0.9, Part IV). |

The plans' own files stayed the source of truth; `reports/PROGRESS.md` records
each phase as it landed.

## 2. Before and after

The audit's findings and where they closed:

| Finding | Closed in | Evidence |
| --- | --- | --- |
| UX-01 module reachable only through a 162-link drawer | phase 1 | directory, home card and drawer quick links; `navigation_test.dart`; `modules-phone-en.png` |
| UX-02 result had no method story and no actions | phase 4 | `results_experience_test.dart`; `result-phone-en.png` |
| UX-03 bottom labels clip at 1.5x text | phase 4 | `home-phone-en-1.5x.png` |
| UX-04 settings runs under the viewport edge | phases 5, 7 | settings golden at 2x text; `a11y_test.dart` |
| UX-05 three layout overflows | phase 0, plus two more in phase 7 | harness fails on any overflow; `pseudo_locale_test.dart` |
| UX-06 wide screens still one 1120 px column | phase 6 | `ode-desktop-split-en.png`; `two_pane_test.dart` |
| UX-07 no empty, loading or retry state | phase 4 | `EmptyState`, `LoadingSkeleton`, `ErrorBanner`, plot retry |
| UX-08 Arabic and others mostly English | phase 7 | `reports/i18n_gaps.md` (152 keys), enforced by `i18n_parity_test.dart` |
| UX-09 no single "verified" signal | phase 4 | `VerifiedBadge` only when the engine verified |
| UX-10 settings reachable from three places | phase 5 | one destination and one shortcut |
| UX-11 example chips below 48 dp | phase 4 | tap-target guideline test |
| UX-12 icon-only actions had no tooltip | phase 1/4 | tooltips plus labelled tap-target guideline |
| UX-13 Persian digits inconsistent | phase 7 | `persian_digits_test.dart`; formulas stay Latin by design |
| UX-14 home hero duplicated the shortcuts | phase 1 | hero explains the workbench, shortcuts moved to navigation |

Screenshots: `reports/ux/before/` (13) against `reports/ux/after/` (20,
including the module directory, a solved ODE, an integral, the
desktop split and the model-manager preview). The golden matrix lives in
`app/test/goldens/matrix/`: 36 images across phone, tablet and desktop, light
and dark, English, Persian, Arabic and German.

## 3. Tests and measurements

Run on 30 November 2026, Linux. Tests and goldens use Flutter 3.47.8, the
version pinned in CI and in `scripts/common/run_tests.sh`; the performance harness was
last run with Flutter 3.50.0 and records that version itself.

- **469** widget and integration tests pass (`cd app && flutter test`), of
  which 36 are golden comparisons and 3 are end-to-end reader flows (open a
  module, solve, read the steps, copy, save, reopen from history).
- `flutter analyze` reports no errors or warnings.
- Accessibility: WCAG contrast computed for every palette in both themes
  (4.5:1 for text, 3:1 for accent on tint), Android tap-target and labelled
  tap-target guidelines on Home and Settings, 200% text on three screens and
  the whole Settings page, and a spoken alternative for every formula.
- Localization: every Persian key exists; every missing key in the ten other
  catalogues is written down in `reports/i18n_gaps.md` (152 today) and the
  test fails in both directions; long-string pseudo-locale at four screens.
- Performance (`reports/ux_perf.md`, Flutter 3.50.0 debug build, no GPU
  raster): first frame 876 ms cold (engine load included) and 213 ms warm, a
  solve renders in 310 ms, and scrolling the expanded answer costs 4.41 ms mean
  per frame (p95 7.23 ms, worst 8.72 ms, 0 of 40 frames over 16 ms).
- The core, SymPy, cross-check and converter suites are untouched by this work;
  their latest results are in `reports/pass_rates.md` and
  `reports/converter.md`.

Reproduce:

```sh
cd app && flutter test                                  # 468 tests, 36 goldens
cd app && flutter test --update-goldens test/ux_matrix_test.dart
cd app && UX_OUT=after flutter test tool/ux_screenshots_test.dart
cd app && flutter test tool/ux_perf_test.dart           # rewrites reports/ux_perf.md
./scripts/common/run_tests.sh                                  # everything; INFINIT_UX_REPORTS=1 adds the two harnesses
```

## 4. What could not be verified here

- **Physical devices.** No phone or tablet was attached, so the camera, the
  whiteboard's palm rejection, haptics and real touch scrolling were exercised
  only in widget tests and the Linux build. `HUMAN_CHECK_UX.md` is the
  10-minute list for the owner; tasks 14 and 15 are device-only.
- **Release rendering.** The performance harness measures build and layout in
  a debug JIT without a raster thread. Frame *paint* cost, shader warm-up and
  jank on a real GPU are not measured.
- **Other platforms' builds.** Android, Windows and iOS were not built in this
  session. The code paths are shared and the widget tests are platform-neutral,
  but a Windows build and an APK are still owed (B-002).
- **Real screen readers.** Semantics are asserted through Flutter's semantics
  tree, not through TalkBack or VoiceOver on hardware.
- **Translations.** Nine of the twelve catalogues fall back to English for the
  keys in `reports/i18n_gaps.md` (152 keys). They need a translator, not a
  test.
- **Model manager.** At the time of this audit it was a preview against a fake
  repository. 1.0.9 replaced it with the local backend in Part IV.

## 5. Recommended next steps

1. Run `HUMAN_CHECK_UX.md` on one Android phone and one Linux desktop; file
   anything that fails as a numbered UX defect.
2. Translate the 152 keys (`reports/i18n_gaps.md`) — the file is the work
   order, and the parity test keeps it honest.
3. Build and smoke-test the Windows and Android packages, then close B-002.
4. Measure release frame times on the target phone before claiming smoothness;
   the current numbers are a lower bound on jank, not a release claim.
5. ~~Finish the anomaly-audit phases 4–7 and publish the bug-hunt report.~~
   Done — see part II below.

## 6. Pointers

- Design contract: `docs/ui_design_system.md` (§10a two-pane, §10b access).
- Audit: `reports/ux_audit.md`; screenshots: `reports/ux/{before,after}/`.
- Performance: `reports/ux_perf.md`.
- Owner checklist: `HUMAN_CHECK_UX.md`.
- Decisions taken along the way: `reports/DECISIONS.md` (D-037 onward).
- Phase log: `reports/PROGRESS.md`.

---

# Part II — bug hunt and anomaly audit

Scope: `BUG_HUNT_AND_FIX_PLAN.md` phases 1–4 and `ANOMALY_AUDIT_PLAN.md`
phases 4–7, on the same branch, after the UI/UX work. Every number below was
measured on this machine; nothing was pushed or released during the audit.

## 7. Findings by severity and category

### Engine and workbench defects

Twenty-three root causes were reduced from the property harnesses and the
sanitizer runs, and each has a minimal case, a fix and a regression test in
`core/test/test_*regressions.cpp`, `test_calculus.cpp` or
`test_ode_policy.cpp`.

| Severity | Root causes | Member symptoms fixed |
|---|---:|---:|
| S1 — wrong answer, crash, hang, or a correct answer refused | 14 | 36 |
| S2 — undefined behaviour, wrong error/flag, unverifiable answer | 8 | 22 |
| S3 — contract/UI defect on a right answer | 1 | 1 |
| **Total** | **23** | **59** |

One further sanitizer finding, ROB-014, is a bounded case that is slow only
under ASan; it is documented as *not a bug* rather than counted as fixed. The
modules covered are ODE (7 symptoms, the last one ODE-007 from phase 5), linear
algebra (18), calculus and topics (19) and cross-cutting robustness (15,
including the implicit-derivative hang the phase 6 fuzz found).

Files: `reports/ode_bugs.md`, `reports/linear_algebra_bugs.md`,
`reports/calculus_bugs.md`, `reports/robustness.md`, and one file per root cause
in `reports/bugs/BUG-001.md` … `BUG-023.md`.

### Process, contract and documentation anomalies

| Category | Findings | Fixed | Open |
|---|---:|---:|---:|
| A — single source of truth / contract / artifact | 5 | 5 | 0 |
| E — documentation drift | 4 | 4 | 0 |
| F — build, packaging and toolchain | 5 | 4 | 1 |
| L — dependency, test-guard and localisation hygiene | 4 | 2 | 2 |
| I — accessibility / plan gap | 1 | 0 | 1 |
| **Total** | **19** | **15** | **4** |

By severity: 6 High (5 fixed), 7 Medium (6 fixed), 6 Low (4 fixed). The table
counts the anomalies raised by this redesign audit (AN-001 … AN-019); the two
later campaigns add their own rows in `reports/anomalies.md`. The open items at
the time of this report were:

- AN-006 — since closed: the text-size menu now reaches 200%
  (`kTextScaleOptions`), with the matrix selectors and settings labels fixed in
  BUG-036.
- AN-007 — `image` 4.3.0 is not upgraded; its only consumer is the scanner being
  replaced.
- AN-010 — the internal `mode:"latex"` diagnostic is English by design; the app
  shows a translated error instead.
- AN-014 — release scripts do not stage `libmathrecog` or a model, so a release
  artifact cannot scan; release is deferred with B-001/B-002.

## 8. Measurements

- Native: 269 `ctest` cases pass, including the new variation-of-parameters
  regressions; the same suite passes under AddressSanitizer + UBSan
  (`reports/asan_ctest.log`).
- Python oracle and cross-check suites: 734 tests pass.
- Flutter: 469 tests pass with the pinned Flutter 3.47.8 (`flutter test`), and
  `flutter analyze --no-fatal-infos` reports no errors or warnings; the 5
  remaining infos are style/import notices (Flutter 3.50.0 adds 100
  `material.dart` deprecation infos, AN-002).
- Fuzzing: 22,908 sanitizer iterations before the session found one hang
  (BUG-023); the rebuilt library then ran 75,153 iterations in 20 minutes with
  the same seed, no crash, no hang and no sanitizer report — see §9.
- Timings: 107 corpus cases take 252 ms total on one run; the slowest is
  17.5 ms. Every call runs in `Isolate.run`, so no case can block a frame.
  `reports/perf_solves.md`.
- Memory: 1,000 mixed solves grow RSS by 12 KiB after the first 100 calls, far
  below a 4 KiB-per-request leak. `reports/memory_solves.md`.
- Internationalisation: 424 engine requests in both languages produce no
  language leak across 212 cases (`reports/i18n_engine.json`).
- Documentation: 15 documented requests, 17 sample equations, 11 method claims,
  7 README claims, 5 limitation probes and 48 stale-phrase checks pass; 107
  corpus responses satisfy the contract (`reports/doc_audit.md`).

## 9. Fuzzing

The driver is `core/fuzz/fuzz_api.cpp`, built by `scripts/audit/fuzz_api.sh`
against `core/build-asan` (clang, `-fsanitize=address,undefined`). It mutates
seed equations with insertions, deletions, bracket floods, truncation and
random Unicode/Persian/Arabic digits, wraps them in all twelve request modes,
and includes deliberately malformed JSON. It requires only that every call
returns a JSON object, so the parser and solver see inputs the fixed corpora do
not contain.

Session 1 (seed `20261130`, 1,800 s) made 22,908 iterations before it stopped
returning: order 10 of `y' = sin(x*y)` (BUG-023, `reports/fuzz_hang.txt`). It
was stopped by hand after 35 minutes; the log records that termination, not a
sanitizer report.

Session 2 ran the rebuilt library with the same seed and a per-call 30-second
watchdog: **75,153 iterations in 1,200.0 s, exit 0**, with no ASan/UBSan report
and no call-timeout. The fixed request now answers `too_complex` in about
0.04 s. The 75,153 requests cover all twelve modes, mutated and random
expressions, Persian/Arabic digits, control characters, bracket floods and
malformed JSON. This is evidence for the inputs it generated, not a proof of
absence; the fixed corpora and the 269 sanitizer tests cover the rest.

## 10. What could not be checked here

- **Android and Windows.** No device and no cross-toolchain; the APK and the
  Windows package are unverified. Linux desktop is the only measured bundle
  (`reports/platform_parity.md`).
- **Clean install/uninstall and signing.** Deferred with the release work
  (B-001/B-002); no signed 1.0.7 artifact was produced.
- **Release raster and real devices.** Frame paint cost, camera, haptics and
  screen readers remain device-owner checks in `HUMAN_CHECK_UX.md`.
- **Translations.** The ten fallback catalogues still miss the documented 152
  keys; a translator is the fix, not a test.
- **Concurrency.** The C ABI has no shared mutable state, but no threaded
  stress test was run.

## 11. Recommended follow-ups

1. Stage `libmathrecog` and its model in the Linux/Windows/Android packaging
   scripts and add a smoke test that a bundled build can scan (AN-014).
2. ~~Decide the in-app text-size ceiling~~ — done: 200% is shipped and guarded
   (D-081, BUG-036).
3. Run `HUMAN_CHECK_UX.md` on one Android phone and one Linux desktop.
4. Translate the 152 keys in `reports/i18n_gaps.md`.
5. Before a release: delete or rebuild the stale 1.0.6 APK, run
   `check_artifacts.sh --strict`, and sign the 1.0.7 artifacts.

---

# Part III — the 1.0.8 release

The work above shipped on 30 November 2026.

- Tag `v1.0.8` points at `90835ac`. The first tag (`d48fe60`, commit `c1ed9b9`)
  failed the Windows job for the reason in AN-019, so the tag was moved after
  `fe3bbd0` and force-pushed.
- CI run
  [`46468684399`](https://github.com/amirx011/infinit/actions/runs/46468684399)
  passed every job: Version and tag, Linux bundle, Windows installer, Android
  APKs and Publish. The release page carries ten assets (Linux tarball, RPM,
  AppImage; universal, arm64-v8a, armeabi-v7a and x86_64 APKs;
  `InfinitLab-1.0.8-Setup.exe`; the portable zip; `SHA256SUMS`) and is the
  latest release.
- The published Linux tarball was downloaded back: its SHA-256 matches
  `SHA256SUMS` and its catalogue contains no app-version string.
- The Settings screen no longer shows the app version — header badge, About
  badge, copied diagnostics and licence page all drop it; the engine version
  stays. Six Settings goldens were regenerated with Flutter 3.47.8 and the
  tests assert the app version is absent.
- The local artifacts in `release/` were rebuilt from `90835ac`, signed where
  applicable, and checked to hide the app version:
  - `infinit-lab-1.0.8-android.apk` — `3a20e7219f1e8922ed6791cc66426bd47166e2450f8d1bb7d8f9ab096c3b1919`
  - `infinit-lab-1.0.8-android-fa.apk` (Myket only, `CN=Infinit Lab`) — `f9511e68afd9d58839a4f8b042133fc14f362a890354cbb6e0953b607349a72a`
  - `infinit-lab-1.0.8-linux-x64.tar.gz` — `269868b148e1deda76a92226114d057bad97f1c2fa5314630d0030672ac612ba`
  - `infinit-lab-1.0.8-x86_64.AppImage` — `00bfe40efa776353300a5346b0e9c1b5ebe107e5518e4c0dd56288c600236838`
- AN-016 is closed: the stale 1.0.6 APK was deleted and the reproducible build
  directories were removed. AN-014 (the recognizer was not staged) is fixed in
  1.0.9; see Part IV.

---

# Part IV — the 1.0.9 release

Scope: ship the neural recognizer inside every build while keeping the template
scanner as the default reader for handwriting, and replace the model-manager
preview with a real local backend.

## What is packaged

- **Model.** `pix2text-mfr` int8, 31 MB, MIT. The files are Flutter assets:
  `encoder_model.onnx`, `decoder_model.onnx`, `vocab.txt`. `ModelProvisioner`
  copies them once into the per-user data directory; a revision stamp makes
  later launches a single stat.
- **Linux.** `libmathrecog.so` (322 KB) and `libonnxruntime.so.1` (35 MB) sit in
  `bundle/lib`, which the tarball and the AppImage carry. The library's RUNPATH
  starts with `$ORIGIN` and the versioned SONAMEs are shipped, so a machine
  without the build tree resolves both (AN-020).
- **Android.** `libmathrecog.so` per ABI (240/152/259 KB) and ONNX Runtime from
  the Maven AAR (36/26/45 MB). The universal APK is 230 MB; per-ABI APKs remain
  available for size-sensitive distribution (AN-022).
- **Windows.** `mathrecog.dll` and `onnxruntime.dll` go into the installer
  folder. ONNX Runtime comes from the official CPython wheel plus a one-symbol
  import library (D-050). This path is not executable on the Linux host, so the
  first Windows CI job is its verification (AN-021).

## Routing and the manager

`ScanRouter` keeps the template scanner in front: a parsed reading with
confidence ≥ 0.55 is returned as-is. Otherwise the neural model runs and wins
only when it parses and is at least as confident; with no package installed the
router is a pass-through. The whiteboard, the gallery/review flow and the camera
confirmation card all go through it, so the 1.0.8 `RecognizerUnavailable`
regression cannot come back through a path that forgot to load a library.

Settings → Models is real on desktop: it lists the built-in scanner, the bundled
int8 package, the optional fp32 package (118 MB, same accuracy, 2.7× slower) and
PosFormer (listed with the reason this runtime cannot run it), installs with a
pinned SHA-256 check, activates, removes, benchmarks with a fixed image, and
imports a folder (`tokenizer.json` is converted to the `vocab.txt` the native
reader expects). Every accuracy line quotes the metric and the sample size;
nothing is estimated.

## Interface change in this release

Two removals were requested while the release was being built. The Linux
tarball and AppImage carry both; the local Android APKs in `release/` predate
this edit, and the published Android files are built by CI from the tag. The
phone bottom dock is gone: search, settings and home
are in the header, and the hamburger drawer now opens with Home, All modules
and Settings followed by the module tree, so the directory is still one tap
away and nothing becomes unreachable. Wide desktops keep the side navigation.
The three-card first-run dialog is gone as well; the app opens on the home
screen with no modal. `navigation_test.dart` asserts the missing
`NavigationBar` and the three drawer links, `widget_test.dart` asserts that
Settings appears in the header and the drawer, and the ten onboarding keys
were removed from the catalogues (the documented gap is 149 keys). The 36
goldens were regenerated with the pinned Flutter 3.47.8.

## Measured on the built artifacts

- The **published tarball**, extracted outside the repository, reads the printed
  benchmark correctly: `x + 1 = 2`. Timing for the app's default `top_n=3` was
  1,541–2,257 ms across three runs on this CPU, decode dominating at
  1,350–1,692 ms (the first breakdown: render 0, preprocess 2.5, encode 188.5,
  decode 1,350.1). That is beam decoding of three whole expressions, not the
  greedy number below.
- The greedy int8 mean latency is **0.247 s** on the research set (n=100,
  `mathrecog_research/reports/quantization.md`); the manager's speed test uses
  `top_n=1` and reports the time it actually measures on the machine.
- Accuracy is unchanged from the research measurements: **15.3% exact** (19/124)
  on the handwriting slice, **18%** on the plainer 100-ink set, **20.2%** at
  oracle@3, **83%** on printed formulas. These were not re-measured by the app,
  and the manager does not claim otherwise.
- Two new tests exercise the packaged path on this machine: the bundled model
  reads the benchmark, and the router returns a reading with its engine named.
  The store tests cover import, tokenizer conversion, activation, removal and
  the refusal to remove the built-in scanner.
- Flutter: **475** tests pass (the 1.0.8 figure plus the new store, router,
  provisioner and manager tests, minus the removed onboarding tests);
  `flutter analyze` reports no errors or warnings.

## Verified and not verified

- Verified locally: Linux bundle, tarball and AppImage contents; the tarball's
  model read above; the `$ORIGIN` resolution with `LD_DEBUG=libs`; the APK's
  `versionCode=109`, three `libmathrecog.so` files, three ONNX Runtime libraries
  and the three model assets; signing by `CN=Infinit Lab`.
- Not verified locally: the Windows installer (no Windows host) and an install
  of the APK on a device or emulator this round. CI builds both; the release is
  not "verified on Windows" until that job passes.

## Local artifacts (SHA-256)

| Artifact | SHA-256 |
|---|---|
| `infinit-lab-1.0.9-linux-x64.tar.gz` | `bee36a8362eab2b02cf8ae9e36e72a7aa1c66bbce4f2b356be64961e410142e1` |
| `infinit-lab-1.0.9-x86_64.AppImage` | `dab80c97299b10cd82329077442b7dda0f736079a7822a888a37188fc24fe4fd` |
| `infinit-lab-1.0.9-android.apk` | `cdd42befe80ad4e8829fdda94d518a26fd8f04797c105ab25e0387f73d3320f3` (pre-UI edit, not the release file) |
| `infinit-lab-1.0.9-android-fa.apk` | `2ab4477f35db42844da3bec5f745eac93e3a29c78b07f4f85bca3f637dfb5731` (pre-UI edit, Persian default, local only) |

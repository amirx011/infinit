# Status

Measured on 2026-12-17 on the Linux host.

- **Milestone:** M1 — Baseline and proof of life (first milestone whose acceptance is not dated here yet).
- **Tag:** `v1.1.6` (57 commits behind `HEAD`; no release since the tag).
- **Commit:** `95222845` (`main`).
- **App version:** `1.1.6+119`; engine version `1.0.0`.
- **Toolchain:** Flutter `3.47.8` (pinned in `.github/workflows/ci.yml` and
  `scripts/common/run_tests.sh`) with Dart `3.13.7`.
- **Not present for measurement:** Android emulator (no device attached), Windows host.

## Build and test commands

Run from the repository root.

| Job | Command |
|---|---|
| Native core build | `./scripts/common/build_core.sh` |
| Native tests | `ctest --test-dir core/build --output-on-failure` |
| SymPy oracle tests | `(cd python && python3 -m pytest -q)` |
| Native ↔ SymPy cross-check | `python3 python/tests/compare_cpp.py` |
| ODE classification audit | `python3 python/bughunt/classify_ode.py` |
| LaTeX converter round-trip | `python3 python/tests/compare_latex.py --random 300` |
| Flutter analysis and widget tests | `cd app && flutter pub get && flutter analyze --no-pub --no-fatal-infos && flutter test --no-pub` |
| All automated gates | `./scripts/common/run_tests.sh` |
| Full baseline log | `reports/m1/baseline_run.log` |

Release builds (`scripts/linux/build_linux.sh`, `scripts/android/build_android.sh`,
`scripts/windows/build_windows.ps1`) were **not** run for this baseline (owner build policy).

## Gates (measured 2026-12-17)

Command: `./scripts/common/run_tests.sh` → exit `0`, `All checks completed.`

| Gate | Result |
|---|---|
| Native build (`build_core.sh`) | OK |
| `ctest` | **276/276** passed |
| App version single source | `1.1.6+119` in sync |
| Audit guards (`check_versions`, `check_license`, `check_i18n`, `check_todos`, `check_sources`, `check_input_guide`, `check_docs`, `check_contract`, `check_artifacts`, `check_packaging`, `check_routes`, `check_study_site`) | all OK; `check_contract`: 107 responses, 0 violations; `check_docs`: 0 problems; `check_routes`: quick |
| `pytest -q` (SymPy oracles) | **1028 passed**, 5 skipped (86.44 s) |
| `compare_cpp.py` | **68 passed**, 1 skipped, 0 failures |
| `classify_ode.py` | **406/406 = 100.0%** (mean 6 ms) |
| `compare_latex.py --random 300` | **324/324 = 100.0%** |
| `flutter analyze --no-pub --no-fatal-infos` | No issues found (2.6 s) |
| `flutter test --no-pub` | **839 passed**, 20 skipped (1:14) |

Not enabled in this baseline run: `INFINIT_FULL_AUDIT` (full route flow),
`INFINIT_FUZZ_SECONDS` (sanitizer fuzz), `INFINIT_UX_REPORTS` (regenerates screenshots and
`reports/ux_perf.md`). `check_packaging` validated the existing Linux bundle and its
runner dependencies; no artifact was rebuilt.

## Known broken items and open regressions

No automated gate fails at `95222845`. Open items carried over from the previous
campaign (from `reports/anomalies.md`, unchanged in this baseline):

- **AN-007 (Low):** `image` 4.3.0 is stale against 4.13.1; not upgraded because its only
  consumer is the classical scanner being replaced.
- **AN-010 (Low, by design):** internal `mode:"latex"` diagnostic returns
  `malformed: unexpected token`; the app never shows it directly.
- **AN-021 (High, unverified):** the Windows build path replaces the broken ONNX Runtime
  download with the CPython wheel and a generated import library; it is unverified on this
  Linux host and awaits a Windows CI run.
- **AN-040 / AN-043 (High/Medium):** handwriting recognition ceiling (class bank coverage);
  measured limits, not regressions.
- **Lockfile drift:** `app/pubspec.lock` in `HEAD` was resolved with Flutter 3.50. Running
  `flutter pub get` under the pinned 3.47.8 rewrites `test_api` 0.7.14 → 0.7.12 and removes
  `listen`; the side effect was reverted for this baseline. Clean checkouts with the pinned
  SDK will rewrite the lockfile again.

## M1 acceptance tracker

Updated 2026-12-19 from the working tree.

| Item | Status |
|---|---|
| `docs/STATUS.md` dated with measured gates | **Done** (2026-12-17 baseline) |
| 10 journeys scripted as `integration_test` (Android emulator + Linux desktop) | **In progress** — `app/integration_test/support/journey_harness.dart` exists (temporary probes removed); `app/integration_test/journeys_test.dart` is missing |
| One command runs journeys 1–9 and prints pass/fail with screenshots | **Partial** — `scripts/common/run_journeys.sh` exists (uncommitted) but fails until `journeys_test.dart` exists; `reports/m1/journeys/` not produced yet |
| 10/10 on Android emulator and Linux | **Not measured** — emulator not running; no journey screenshots yet |
| Windows release-artifact smoke recorded | **Not measured** (no Windows host) |
| Every hand-found bug becomes a regression test | **In progress** — `det(<matrix literal>)` routing fixed in `kernel_client.dart` with regression in `native_engine_test.dart`; `flutter test --no-pub test/native_engine_test.dart` passed 40/40 on 2026-12-19; remaining bugs pending |

## Media refresh — 2026-12-18 (outside M1, owner override)

Done:

- Refreshed `docs/images/overview.png`, `docs/images/mobile.png` and
  `docs/images/github/*.png` from the real widget-tree captures with
  `FLUTTER_SDK=/home/RooTx/flutter bash scripts/common/regenerate_github_images.sh`
  (14 capture tests passed). Added a real Notebook capture
  (`desktop-notebook-dark.png`, plus a scrolled results plate) and the
  `11-desktop-notebook-dark.png` gallery image.
- Built the 30-second English desktop film from the real desktop captures in
  `docs/store/captures/en-extra/`, with kinetic type, an original synthesized
  score and synced sound design. The `video` folder was moved out of the
  repository to `~/videos/` (`infinit-30s.mp4`, sources and proof there).
  Final cut timeline: 0–5 s Notebook (expanded derivative step, inline plot,
  integral `1/3` and limit `1`); 5–10 s ODE answer → solution path steps;
  10–13.5 s direction field; 13.5–17.5 s determinant with steps 1–4; 17.5–22 s
  exactly three 3D shots (space curve, Gaussian-curvature surface, implicit
  saddle); 22–26 s probability and statistics (normal CDF graph, solution path
  steps 1–2, descriptive statistics); 26–30 s end card. The settings shot and
  triptych were removed. New real captures added to
  `app/test/store_screens_test.dart` (`'English desktop stats extras'`,
  `'English desktop notebook steps'`). Source: `~/videos/film.py`,
  `~/videos/audio.py`, `~/videos/make.py`, `~/videos/preview.py`,
  `~/videos/edit.json`.

Measured on the delivered file:

- ffprobe: 30.000 s, 1800 frames, 1920×1080 progressive 60 fps, H.264 yuv420p
  bt709/tv, AAC stereo 48 kHz; full decode OK.
- `review.py` (`--web --auto --launch --html --cues --edit`): no errors;
  Rec.709 tags OK; 55 cues checked, all within ±4 frames; 26.0 s product/action;
  clear script 1312 frames (21.87 s); loudness −14.4 LUFS, true peak −1.6 dBTP.
- `tempo.py`: median changed area 1.2%; flagged slow passages are the two
  readability holds (direction field 5.0–8.4 s, probability/statistics
  22.4–25.9 s) and the stationary end card.
- `listen.py`: listening-room guide generated for the cues. Direct listening
  was not possible on this host; the score and mix were checked by levels,
  spectrum, cue contacts and mono/stereo probes.

Rebuild: `python3 ~/videos/make.py --picture` after picture/source edits
(`--audio` only for score changes; cached parts under `~/videos/build/`).
Next: nothing required for this request; no release artifacts were rebuilt.

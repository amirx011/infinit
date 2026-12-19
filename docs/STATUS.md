# Status

Updated 2026-12-19. Numbers here are measured, never estimated; the command that
prints each one is listed next to it. Rerun before quoting.

- **HEAD:** `b8a7a32a`. **Last release:** `v1.1.6` (10 assets); nothing published since.
- **Version:** app `1.1.6+119`, engine `1.0.0`.
- **Toolchain:** Flutter `3.47.8` / Dart `3.13.7`, pinned in `.github/workflows/ci.yml`.
- **Hosts:** Linux; Android emulator `emulator-5554` (API 30, x86_64). No Windows host.

## Gates

One command, exit `0` means green: `./scripts/common/run_tests.sh`.

| Gate | Last measured 2026-12-17 at `95222845` |
|---|---|
| Native build + `ctest` | OK, 276/276 |
| `pytest -q` (SymPy oracles) | 1028 passed, 5 skipped |
| `compare_cpp.py` | 68 passed, 1 skipped |
| `classify_ode.py` | 406/406 = 100% |
| `compare_latex.py --random 300` | 324/324 = 100% |
| `flutter analyze` | no issues |
| `flutter test` | 839 passed, 20 skipped |
| Audit guards (12) | all OK |

Full log: `reports/m1/baseline_run.log`. HEAD has moved 60+ commits since; rerun
before quoting these numbers.

## M1 acceptance

| Item | State |
|---|---|
| This file dated with measured gates | done (2026-12-17) |
| One smoke journey on Linux + Android emulator | **not written** — `journeys_test.dart` missing |
| Three risky paths walked by hand, screenshotted | **not measured** |
| Windows artifact smoke | **not measured** (no Windows host) |
| Hand-found bug → regression test | 1 of N: `det(<matrix literal>)` (`accb76bb`), 40/40 on 2026-12-19 |

Scope changed 2026-12-19 (owner decision): ten device journeys became one smoke
journey plus one manual pass. Reason in `docs/NEXT.md`.

## Known broken / open

- **Lockfile drift:** `app/pubspec.lock` in HEAD was resolved with Flutter 3.50; `pub get`
  under the pinned 3.47.8 rewrites `test_api` and drops `listen`. Do not commit it.
- **AN-007 (Low):** `image` 4.3.0 stale against 4.13.1; its only consumer is the scanner
  being replaced.
- **AN-010 (Low, by design):** internal `mode:"latex"` diagnostic returns `malformed`.
- **AN-021 (High, unverified):** the Windows build path is unverified on a Windows runner.
- **AN-040 / AN-043 (High/Medium):** handwriting ceiling — measured limits, not regressions.

## Next three tasks

1. Write `app/integration_test/journeys_test.dart` (one smoke journey, printing
   `JOURNEY <n> PASS|FAIL`).
2. Run `scripts/common/run_journeys.sh linux`, then `... android`; iterate to PASS.
3. Walk the three risky paths by hand, screenshot into `reports/m1/`, then date this file.

File map, per-journey notes and the measured probe strings for the smoke journey:
`docs/infinit-docs/m1-journeys.md`.

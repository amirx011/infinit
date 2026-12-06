# Baseline before the bug hunt

Measured on the feature branch before phase 1 changes:

- `ctest --test-dir core/build`: 266 tests, all passing (includes 250 sweep
  cases).
- `python3 -m pytest -q` (python/): 726 tests, all passing.
- `python/tests/compare_cpp.py`: 68 cross-check cases, all passing.
- `flutter analyze`: no issues; `flutter test`: 373 tests, all passing.
- ODE classification on the new 406-case corpus: 90.8% before the fixes.

Note: the 266 count includes the 250 one-per-case sweep tests.

Toolchain: Flutter 3.47.8 (the version pinned in `.github/workflows/ci.yml`
and in `scripts/run_tests.sh`) with Dart 3.13.7; a local Flutter 3.50.0 with
Dart 3.14.0 also builds the app. Goldens are generated with the pinned 3.47.8
(AN-017).

## Current campaign baseline (2026-12-06, after Phase 6b)

Measured on `main` at `45197e6` before the geometry hardening fixes:

- `ctest --test-dir core/build`: **270/270** passed (the 250 sweep tests plus
  the unit and regression binaries).
- `python3 -m pytest -q` (from `python/`): **800** passed.
- `python/tests/compare_cpp.py`: **68** passed, 1 skipped, 0 failures.
- `python/bughunt/classify_ode.py`: **406/406 = 100.0%**
  (`reports/ode_classification.md`).
- `python/tests/compare_latex.py --random 300`: **324/324 = 100.0%**.
- Flutter (3.50.0 local; CI pinned to 3.47.8): `flutter test` 526 passed,
  19 skipped; `flutter analyze` 111 info-only `deprecated_member_use` notices,
  0 warnings, 0 errors (AN-002).
- `scripts/run_tests.sh` (`INFINIT_FULL_AUDIT=1`): exit 0,
  `All checks completed.`
- Audit guards individually: `check_versions`, `check_license`, `check_i18n`
  (6 tests), `check_todos`, `check_docs` (0 problems), `check_contract`
  (107 responses, 0 violations), `check_artifacts` (1.0.9), `check_routes`
  (quick) all OK.

The geometry property harness added in this campaign
(`python/bughunt/geometry_hunt.py`) covers 399 polygon-clip cases (convex and
concave subjects, convex collinear windows), 400 convex-hull cases (including
near-equal rationals and duplicates), the cube and octahedron mesh
simplifications at several targets, and the three global-surface cases; all
pass with independent exact oracles. Its measured output is quoted in
`reports/PROGRESS.md`.

## UI/UX campaign baseline (2026-12-06, at `e37df74`)

Measured on the app shell, not on isolated widgets, at the two contract sizes
and in the six shipped catalogues.

| Sweep | Before | After |
|---|---|---|
| All reachable pages, 320×568 dp at 1.25, `en`/`fa` | 106 overflows (102 inline maths, 2 Wronskian, 2 study library) | 0 |
| All 219 page indices, 320×568 dp at 1.25, `de`/`es`/`fr`/`ru` | 56 overflows (50 scan labels, 6 math-input suffixes) | 0 |
| All 219 page indices, 390×844 dp at 1.0, six catalogues | 21 overflows (Russian scan labels) | 0 |
| Inline-formula scale ratio (1.25 / 1.0) | 1.5625 | 1.25 |
| `flutter test` (local 3.50.0) | 526 passed / 19 skipped | 529 passed / 19 skipped |

The “before” sweeps were taken as fixes landed, so the counts are per evidence
source rather than one additive total. Evidence: `/tmp/opencode/ui_sweep_320b.log`,
`/tmp/opencode/ui_sweep_all6.log`, `/tmp/opencode/ui_sweep_390_all6.log`,
`/tmp/opencode/ui_sweep_320c.log`, `/tmp/opencode/ui_sweep_320e.log`; after:
`/tmp/opencode/ui_sweep_320f.log`, `/tmp/opencode/ui_sweep_390_after.log`.
The permanent matrix is `app/test/narrow_layout_test.dart`.

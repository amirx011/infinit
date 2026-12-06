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

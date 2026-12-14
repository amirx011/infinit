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
and in `scripts/common/run_tests.sh`) with Dart 3.13.7; a local Flutter 3.50.0 with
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
- `scripts/common/run_tests.sh` (`INFINIT_FULL_AUDIT=1`): exit 0,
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

## Maths-rendering and 200% campaign (2026-12-06, at `d2a7cb2`)

The layout campaign stopped at a 125% ceiling. Raising the product ceiling to
200% and auditing every formula the app can show produced these measurements.

| Probe | Scope | Before | After |
|---|---|---|---|
| Six-catalogue shell sweep, 320×568 dp at 2.0 | all 219 page indices × 6 catalogues | 234 errors (228 matrix selectors, 6 settings `RangeError`) | 0 |
| Six-catalogue shell sweep, 320×568 dp at 1.5 | 9 key screens × 6 catalogues (permanent matrix) | not measured (new size) | 0 |
| Catalogue formulas, inline style, 320 dp at 1.25 | 1,554 unique `$…$` formulas across six catalogues | 0 parse/layout failures | 0 |
| Catalogue sentences through `MathText`, LTR and RTL, at 1.25 and 2.0 | 2,629 `en`/`fa` strings containing maths | 0 failures | 0 |
| Static `ExView`/theorem formulas, text and display styles | 304 formulas | 0 failures | 0 |
| Engine-returned LaTeX, both styles | 258 unique strings from 107 default requests | 0 failures | 0 |
| Fitted-formula readability at 320 dp and 2.0 | 1,554 catalogue formulas | 841 reduced, min 0.127, p10 0.294, median 0.589, no full-size view | same fitting, plus a tap-to-enlarge dialog at 22 px (100%, scaled with the reader) |
| `spokenMath` operators | `\leq`, `\geq`, fractions, roots, degrees, arrows, Greek | stray `q`, lost operands, stripped symbols | named correctly |

Evidence: `/tmp/opencode/ui_sweep_200.log` (234 errors before),
`/tmp/opencode/ui_sweep_200b.log` (0 after), `/tmp/opencode/math_corpus_probe.log`,
`/tmp/opencode/math_text_probe.log`, `/tmp/opencode/static_math_probe.log`,
`/tmp/opencode/engine_math_probe.log`, `/tmp/opencode/math_shrink_probe.log`.
Permanent guards: `app/test/narrow_layout_test.dart`,
`app/test/math_text_test.dart`, `app/test/math_corpus_test.dart`,
`app/test/a11y_test.dart`.

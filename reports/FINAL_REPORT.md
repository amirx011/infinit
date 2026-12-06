# Bug-hunt and anomaly audit — final report

**Date:** 6 December 2026. **Branch:** `main`. **Base commits:** `45197e6`
(Phase 6b geometry complete) for Part I and `e37df74` for Part II. This report
covers both campaigns: the bug-hunt and anomaly audit of the Phase 5/6
geometry workbenches (Part I) and the UI/UX layout audit of the whole app
(Part II). The earlier UI/UX redesign report is preserved as
`reports/UIUX_REDESIGN_REPORT.md`; its evidence also remains in
`reports/ux_audit.md`, `reports/PROGRESS.md` and the git history.

## 1. Method

The two reference plans (`references/BUG_HUNT_AND_FIX_PLAN.md` and
`references/ANOMALY_AUDIT_PLAN.md`) were followed in order:

1. Re-ran every existing harness on the untouched engine and recorded the
   baseline.
2. Read the Phase 5/6 geometry code for contract drift, exactness leaks and
   unguarded arithmetic.
3. Built an independent property harness with exact oracles; every suspected
   finding was reproduced as a raw request before it was called an engine bug.
4. Fixed the engine, added a regression case, rebuilt, and re-ran the full
   suite and all guards.
5. Recorded each fix as a BUG write-up and an anomaly row, with the measured
   command and the exact input.

No test was deleted, skipped, weakened or special-cased. No numeric fallback
claims an exact answer. `core/src/linalg.cpp` was not modified. No release
build or packaging was run in this campaign.

## 2. Gates

| Gate | Baseline (`45197e6`) | Final |
|---|---|---|
| `ctest --test-dir core/build` | 270/270 | 270/270 |
| `pytest -q` (from `python/`) | 800 passed | 801 passed |
| `python/tests/compare_cpp.py` | 68 passed / 1 skipped | 68 passed / 1 skipped |
| `classify_ode.py` | 406/406 = 100.0% | 406/406 = 100.0% |
| `compare_latex.py --random 300` | 324/324 = 100.0% | 324/324 = 100.0% |
| Geometry topics, default requests | 39/39 `ok` | 39/39 `ok` and `verified` |
| Geometry property harness | not available | 399 clip + 400 hull + mesh + surface, 0 failures |
| UI overflow sweep, 320 dp at 1.25, six catalogues | 106 overflows in en/fa alone, more in the other catalogues | 0 |
| UI overflow sweep, 390 dp at 1.0, six catalogues | 21 (Russian scan labels) | 0 |
| `scripts/run_tests.sh` (`INFINIT_FULL_AUDIT=1`) | exit 0, `All checks completed.` | exit 0, `All checks completed.` |
| Flutter `test` (local 3.50.0) | 526 passed / 19 skipped | 529 passed / 19 skipped |
| Flutter `analyze` (local 3.50.0) | 0 errors / 0 warnings, 111 infos | 0 errors / 0 warnings, info-only notices |
| Audit guards | all OK | all OK |

The Flutter info notices are the tracked `deprecated_member_use` notices of
AN-002; CI and `run_tests.sh` pin Flutter 3.47.8, which is clean.

## 3. Per-module result

The campaign did not change the large-corpus rates; it fixed concrete
contract and exactness defects inside modules whose aggregate rate was already
high. The honest comparison is therefore the corpus table plus the targeted
regressions.

| Module | Harness / corpus | Before | After |
|---|---|---|---|
| ODE classification | `classify_ode.py`, 406 cases | 406/406 | 406/406 |
| Linear algebra | `linalg_hunt.py`, 1,000 per feature | 1,000/1,000 per feature | 1,000/1,000 per feature |
| Calculus | `calculus_hunt.py`, 1,000 per class | 1 range-limited case, rest 1,000/1,000 | same (unchanged) |
| Topics | `topic_hunt.py --cases 100` | 100/100 per feature | 100/100 per feature |
| Geometry topics | default-request sweep, 39 ids | 39/39 `ok` | 39/39 `ok` and `verified` |
| Geometry input contract | targeted symbolic-field cases | verified wrong answers (BUG-029) | all six fields refuse `geom_bad_data`; `pi` still verifies |
| Polygon clipping | new exact property harness | targeted cases failed | 399/399 cases, 0 failures |
| Convex hull | new exact property harness | targeted cases failed | 400/400 cases, 0 failures |
| Mesh simplification | new invariant harness | bounds claim false | all cube/octahedron/perturbed-cube targets, 0 failures |
| Global surfaces | new identity harness | repo oracle tests only | Gauss–Bonnet, holonomy, minimal surface, 0 failures |

The geometry harness is committed as `python/bughunt/geometry_hunt.py`; it
uses `Fraction` arithmetic for clipping and hulls and independent
topology/volume checks for meshes.

## 4. Fixed bugs

| BUG | Module | Defect | Evidence |
|---|---|---|---|
| BUG-024 | geometry input parsing | list parsers split `sqrt(2)` into `sqrt` and `2`; valid exact inputs refused with a misleading parse error | hull, clip and 3D-matrix regression tests |
| BUG-025 | convex hull | `double` sorting collapsed near-equal rationals and could drop an extreme point; the `double` bounding box rejected a correct narrow hull | `100000000+1/100000000` width and six near-equal collinear points |
| BUG-026 | mesh simplification | `check.geom_mesh_bounds` promised the true input box but allowed 25 % padding; an output vertex at `z=1.06618` passed with input `z_max=1.05` | perturbed cube, target 5 |
| BUG-027 | quadratic forms | irrational symmetric matrix reported `signature=(0,0,0)`, rank 0 and `indeterminate`; `1,sqrt(2);sqrt(2),1` is indefinite with signature `(1,1,0)` | 2×2 and 3×3 irrational matrices |
| BUG-028 | polygon clipping | a convex window with a collinear boundary point was rejected as non-convex | `0,0;2,0;4,0;4,4;0,4` clips to area 16 |
| BUG-029 | geometry inputs | an unbound symbol was read as zero: `subject="0,0; a,0; 0,1"` returned a verified `area = 0`, and a symbolic 3D matrix mixed `det = a` with quaternion/SVD computed from `a = 0` | clip, hull, mesh, 2D/3D transform, quadratic form and least-squares regressions |

Full write-ups are in `reports/bugs/BUG-024.md` … `BUG-029.md`; the anomaly
rows are AN-023 … AN-028 in `reports/anomalies.md`. Decisions D-073 … D-076
record the design choices.

## 5. What changed in the engine

* `core/src/geom_common.hpp` — one `geom::listTokens` tokenizer shared by the
  geometry parsers; balanced parentheses stay in a token, unmatched enclosing
  parentheses are trimmed. `geom::requireNumericEntry` refuses an unbound
  symbol in a coordinate or list entry, while `pi` and `e` stay valid.
* `core/src/geometry_proj.cpp` — exact `signOf` for rational expressions;
  exact `onSegment`; collinear turns allowed in a convex clip window; exact
  lexicographic hull ordering and exact bounding box; QEM optimal positions
  clamped to the true input box and the bounds check made truthful.
* `core/src/geometry_lin.cpp` — the same tokenizer for matrix and coordinate
  lists; numeric eigenvalue fallback for 2×2 and 3×3 quadratic forms with
  irrational entries, labelled `closed_form=false` and warned.
* `python/tests/test_geometry_topics.py` — regression coverage for all six
  bugs, including parenthesised points, `sqrt(2)`, near-equal rationals, the
  perturbed-cube bounds case, the numeric quadratic form and the refused free
  symbols.
* `python/bughunt/geometry_hunt.py` — the independent property harness.

## 6. Remaining and unverified

* **Convex-hull integer range.** A hull perimeter can still exceed the checked
  integer range for very large denominators; the smallest observed case uses a
  denominator of `10^10`. The engine returns `integer_overflow` and no answer,
  which is an honest range refusal, not a wrong result. It is recorded as an
  accepted limit.
* **QEM is numeric by design.** The simplified mesh, volume and collapse error
  are numeric (`closed_form=false`, `warning.geom_mesh_numeric`); the volume is
  diagnostic and is not exactly preserved. The workbench now guarantees the
  topology, orientation, non-degeneracy, face-count and bounds checks it
  advertises.
* **Global-surface transport is numeric.** The holonomy check compares modulo
  a full turn, because a holonomy is only defined modulo `2π`; the quadrature
  and RK4 results carry their numeric warnings.
* **Toolchain drift.** The local Flutter 3.50.0 shows 111 info-only
  `deprecated_member_use` notices; this is AN-002, and the pinned CI SDK
  (3.47.8) is clean. No release artifact was built in this campaign.
* **Not re-measured here:** Windows and Android builds, device installation,
  and handwriting accuracy. The campaign did not change the scanner or the
  release scripts.

## 7. Reproduce

```sh
cd /home/RooTx/Desktop/infinit
./scripts/build_core.sh
ctest --test-dir core/build --output-on-failure
cd python && python3 -m pytest -q
python3 tests/compare_cpp.py
python3 bughunt/classify_ode.py
python3 tests/compare_latex.py --random 300
python3 bughunt/geometry_hunt.py
cd .. && FLUTTER_BIN=/tmp/opencode/flutterwrap INFINIT_FULL_AUDIT=1 ./scripts/run_tests.sh
```

The authoritative full-suite log for this report is
`/tmp/opencode/full_suite_final2.log` (final HEAD, exit 0); the guard logs are
`/tmp/opencode/check_*.log`.

---

# Part II — UI/UX bug hunt (2026-12-06)

## 8. Method

The engine campaign was followed by the same discipline on the interface. The
redesign report and `reports/ux_audit.md` were read first, then every reachable
page was built inside the real application shell and the Flutter error stream
was captured. A finding was only called a UI bug when it reproduced from the
app's own navigation at a supported size.

The contract is **320×568 dp at the largest in-app text size
(`kTextScaleOptions.last = 1.25`) and 390×844 dp at 1.0, in all six shipped
catalogues** (`en`, `fa`, `de`, `es`, `fr`, `ru`). This is stricter than the
previous audit, which tested 1.5x and 2.0x through the settings value even
though the shell clamps that value to 1.25; the corrected claim is AN-029.
Decisions D-077 … D-080 record the contract, the single-scale inline maths,
the width-based label degradation and the 200% correction.

The sweep is a throwaway harness; its permanent form is
`app/test/narrow_layout_test.dart`. Screenshot regeneration remains opt-in
(`INFINIT_UX_REPORTS=1`) and was not run, so no golden was changed.

## 9. Per-screen result

| Screen | Defect before | After |
|---|---|---|
| Home | scan label overflowed in `de`/`es`/`fr` at 320 dp and `ru` at 390 dp | 0 |
| ODE workbench | same scan label; math-input suffix row overflowed in `ru` | 0 |
| Wronskian | add-function row overflowed by 125 px (en) / 109 px (fa) | 0 |
| Theorem catalogue | pitfall header text overflowed | 0 |
| Topic workbenches (all) | 102 inline-formula `RenderLine` overflows over 51 pages, widest 368 px | 0 |
| Curriculum / study articles | inline formulas double-scaled (1.5625x at 1.25) | single scale, over-wide formulas fitted |
| Study library | card footer overflowed 101 px (en) / 18 px (fa); long stat labels did not wrap | 0 |
| Settings | no overflow at 1.25 in any catalogue; the raw-2.0 test now covers it alone | 0 |
| All other reachable pages | covered by the six-catalogue sweep | 0 |

The “before” numbers come from successive sweeps as fixes landed, so they are
not one additive total: the first en/fa sweep at 320 dp recorded 106, the
`de`/`es`/`fr`/`ru` sweep added 56, and Russian at 390 dp added 21. The final
sweep of all 219 page indices in all six catalogues records **0 at both
sizes**. Logs: `/tmp/opencode/ui_sweep_320b.log`,
`/tmp/opencode/ui_sweep_all6.log`, `/tmp/opencode/ui_sweep_390_all6.log`
(before) and `/tmp/opencode/ui_sweep_320f.log`,
`/tmp/opencode/ui_sweep_390_after.log` (after).

## 10. Fixed bugs

| BUG | Where | Defect | Evidence |
|---|---|---|---|
| BUG-030 | `app/lib/src/widgets.dart` | inline formulas were scaled twice by the `WidgetSpan` and `textScaleFactor` (1.5625x at 1.25) and had no width bound | 102 overflows → 0; formula height ratio asserted at 1.25 |
| BUG-031 | `app/lib/src/scanner/scan_button.dart` | the localized scan label overflowed its suffix slot in four catalogues | 50 + 21 overflows → 0; icon-only form keeps the tooltip |
| BUG-032 | `app/lib/src/pages/wronskian_page.dart` | fixed `Row` of add button + 96 dp field overflowed at 320 dp | 2 → 0 |
| BUG-033 | `app/lib/src/pages/theorems_page.dart` | pitfall header `Text` was unbounded in an icon row | 3 → 0 |
| BUG-034 | `app/lib/src/pages/study_library_page.dart` | card footer `Text` + `Spacer` + arrow overflowed; `_Stat` label did not wrap | 2 → 0 |
| BUG-035 | `app/lib/src/ux/math_input.dart` | suffix `Row` inserted the trailing control unconstrained and pushed the keypad button out | 6 → 0 at 320 dp |

Full write-ups are in `reports/bugs/BUG-030.md` … `BUG-035.md`; anomaly rows
are AN-029 … AN-035. AN-029 is the corrected 200% claim (test/doc fixed, the
product ceiling left open); the rest are the six layout defects.

## 11. What changed in the interface

* `app/lib/src/widgets.dart` — `MathText` passes `textScaleFactor: 1` to
  `Math.tex` and wraps the result in `FittedBox(fit: BoxFit.scaleDown)`.
* `app/lib/src/scanner/scan_button.dart` — `LayoutBuilder` + `TextPainter`
  decide between the labelled and icon-only button from the measured width.
* `app/lib/src/ux/math_input.dart` — the trailing suffix control is
  `Flexible`.
* `app/lib/src/pages/wronskian_page.dart` — the control row is a `Wrap`.
* `app/lib/src/pages/theorems_page.dart` — the pitfall title is `Expanded`.
* `app/lib/src/pages/study_library_page.dart` — the card footer count is
  `Expanded` without a `Spacer`; the `_Stat` label is `Flexible`.
* `app/test/narrow_layout_test.dart` — new permanent 3-test matrix: six
  catalogues × eight key pages at 320 dp/1.25, Russian at 390 dp/1.0, and the
  inline-maths scale ratio.
* `app/test/a11y_test.dart` — the misleading “200%” test now asserts the real
  in-app ceiling; a separate test keeps a raw 2.0 `MediaQuery` on
  `SettingsPage` alone. No assertion was removed or weakened.

## 12. Remaining and unverified

* **The in-app text ceiling is still 1.25 (AN-029).** Raising it to 150%/200%
  needs new option labels and a full six-catalogue layout pass. This report
  does not claim any screen works at 200%.
* **The widest formula is reduced to about 43% of its natural width** on a
  320 dp phone (the convolution blurb, D-078). It stays inside the column and
  is readable, but small; the same formula is full size on wider phones.
* **Six catalogues still lag on prose keys** listed in
  `reports/i18n_gaps.md`; this campaign did not change the catalogue content.
* **Screenshots and goldens were not regenerated.** The opt-in UX report was
  not run, so `reports/ux/` is unchanged and no golden was re-baselined.
* **Not measured here:** physical-device rendering, system-level 200% text,
  screen readers, Windows/Android builds and release packaging. The
  accessibility semantics tests pass; the device-owner checks remain in
  `HUMAN_CHECK_UX.md`.

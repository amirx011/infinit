# Bug-hunt and anomaly audit — final report

**Date:** 6 December 2026. **Branch:** `main`. **Base commit:** `45197e6`
(Phase 6b geometry complete). This report covers the bug-hunt and anomaly
campaign run on the Phase 5/6 geometry workbenches. The earlier UI/UX redesign
report is preserved as `reports/UIUX_REDESIGN_REPORT.md`; its evidence also
remains in `reports/ux_audit.md`, `reports/PROGRESS.md` and the git history.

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
| `scripts/run_tests.sh` (`INFINIT_FULL_AUDIT=1`) | exit 0, `All checks completed.` | exit 0, `All checks completed.` |
| Flutter `test` (local 3.50.0) | 526 passed / 19 skipped | 526 passed / 19 skipped |
| Flutter `analyze` (local 3.50.0) | 0 errors / 0 warnings, 111 infos | 0 errors / 0 warnings, 111 infos |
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

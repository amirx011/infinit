# Pass rates before and after the bug hunt

Every "before" number was measured by running the *current* harness against the
engine of the previous phase, built from a detached worktree at the commit named
in the table. That keeps the generator, the seed and the oracle identical, so the
difference is the engine and nothing else. Every "after" number is the final run
of the same harness on the current engine.

Seed `20261129` throughout. The corpora are the ones committed in
`python/bughunt/`; the JSON reports are in `reports/`.

## Modules

| module | harness | cases | before | after | delta |
|---|---|---|---|---|---|
| ODE classification | `classify_ode.py` | 406 | 90.8% | 406/406 = 100% | +9.2 pts |
| Linear algebra | `linalg_hunt.py` | 31 025 | 24 667/31 025 = 79.51% | 31 025/31 025 = 100% | +20.49 pts |
| Calculus | `calculus_hunt.py` | 17 000 | 16 982/17 000 = 99.89% | 16 999/17 000 = 99.994% | +0.1 pts |
| Topics | `topic_hunt.py` | 13 400 | 13 328/13 400 = 99.46% | 13 400/13 400 = 100% | +0.54 pts |

The one calculus case that does not pass is not a wrong answer: it is a
derivative whose exact result leaves int64, counted as `range_limited` and
reported as `integer_overflow` (BUG-001). It is a documented range limit, not a
failure of the mathematics.

The "before" engines: linear algebra from `cae243e` (pre-phase-2), calculus and
topics from `df1ab97` (pre-phase-3). ODE is from before `cae243e`.

### Where the before-failures were

| linear algebra feature | before | after |
|---|---|---|
| `diagonalize` | 660/1 000 | 1 000/1 000 |
| `rank` | 576/1 000 | 1 000/1 000 |
| `svd` | 529/1 000 | 1 000/1 000 |
| `power_iteration` | 516/1 000 | 1 000/1 000 |
| `iterative` | 425/1 000 | 1 000/1 000 |
| `symmetric` | 361/1 000 | 1 000/1 000 |
| `power` | 351/1 000 | 1 000/1 000 |
| `similarity` | 347/1 000 | 1 000/1 000 |
| `inverse`, `det`, `lu` | 332–335/1 000 | 1 000/1 000 |
| `linear_solve` | 311/1 000 | 1 000/1 000 |
| `fft`, `matrix_exp` | 323–334/1 000 | 1 000/1 000 |
| `projection`, `gram_schmidt`, `qr`, `least_squares` | 20–126/1 000 | 1 000/1 000 |
| edge cases | 3/25 | 25/25 |

| topic feature | before | after |
|---|---|---|
| `inverse_laplace` | 192/200 | 200/200 |
| `fourier_convergence` | 192/200 | 200/200 |
| `system_fundamental` | 192/200 | 200/200 |
| `error_convergence` | 192/200 | 200/200 |
| `local_linearization` | 192/200 | 200/200 |
| `bvp_nonhomogeneous` | 192/200 | 200/200 |
| `pde_separation` | 192/200 | 200/200 |
| `system_theory` | 192/200 | 200/200 |
| `transcendental` | 192/200 | 200/200 |

| calculus feature | before | after |
|---|---|---|
| `series` | 992/1 000 | 1 000/1 000 |
| `envelope` | 992/1 000 | 1 000/1 000 |
| `derivative` | 998/1 000 | 999/1 000 + 1 range limit |

## Robustness

| check | cases | before | after |
|---|---|---|---|
| `fuzz_api.py` `json` | 2 500 | — | 2 500 pass, 0 crashes, 0 hangs |
| `fuzz_api.py` `expression` | 2 500 | — | 2 500 pass |
| `fuzz_api.py` `topic` | 2 436 | — | 2 436 pass |
| determinism | 127 | — | 0 mismatches |
| en/fa parity | 127 | — | 0 math, 0 text differences |
| adversarial timeouts | 25 | — | 0 problems, 1 slow (bounded) |
| `ctest` under ASan+UBSan | 269 | — | 269 pass, 0 reports |
| sampled corpora under ASan | 5 315 | — | 5 315 pass, 0 reports |

The fuzz families had no "before" run: the harness was written for this phase.
The defects it found are listed in `reports/bugs/BUG-020.md` and `BUG-021.md`.

## Regressions

No pass rate dropped. The full gate after the fixes:

* native `ctest`: 269/269
* SymPy oracle tests: 733/733
* native ↔ SymPy cross-check: 68 pass, 1 skipped
* ODE classification: 406/406
* LaTeX → expression converter: 324/324 (15 skipped)
* recognizer: 200/200
* Flutter widget tests: 377/377

## How to reproduce

```
python3 python/bughunt/classify_ode.py
python3 python/bughunt/linalg_hunt.py   --json reports/linear_algebra_hunt.json
python3 python/bughunt/calculus_hunt.py --json reports/calculus_hunt.json
python3 python/bughunt/topic_hunt.py    --json reports/topic_hunt.json
python3 python/bughunt/fuzz_api.py --cases 2500 --json reports/robustness_fuzz.json
python3 python/bughunt/robustness.py all --json reports/robustness.json
```

`python/bughunt/linalg_hunt.py --help` lists `--lib`, `--cases`, `--seed` and
`--json`; `calculus_hunt.py` adds `--limit` for a sanitizer run.

## Geometry campaign (2026-12-06)

The Phase 5/6 geometry work did not change the four corpus rates above; the
campaign found contract and exactness defects whose failing cases were outside
those corpora. The new exact property harness is
`python/bughunt/geometry_hunt.py`.

| module | harness | before | after |
|---|---|---|---|
| Geometry topics, default requests | 39 ids | 39/39 `ok` | 39/39 `ok` and `verified` |
| Polygon clipping | `geometry_hunt.py` (exact `Fraction` oracle) | targeted cases failed (BUG-024, BUG-028) | 399 cases, 0 failures |
| Convex hull | `geometry_hunt.py` (exact monotone chain) | targeted cases failed (BUG-024, BUG-025) | 400 cases, 0 failures |
| Mesh simplification | `geometry_hunt.py` (topology, volume, bounds) | bounds claim false (BUG-026) | all targets, 0 failures |
| Quadratic forms | SymPy oracle | irrational 2×2 reported `(0,0,0)`, rank 0 (BUG-027) | numeric inertia `(1,1,0)`, rank 2, `closed_form=false` |
| Global surfaces | `geometry_hunt.py` (Gauss–Bonnet, holonomy, minimal surface) | repo oracle tests only | 0 failures |
| Geometry input contract | targeted symbolic-field cases | `verified=true` with `area=0` for a symbolic clip subject (BUG-029) | every field refuses `geom_bad_data`; `pi` still verifies |

## UI/UX campaign (2026-12-06)

The engine rates above are unchanged by the UI work. The UI harness is a
full-shell overflow sweep, so its unit is a captured `RenderFlex`/`RenderLine`
error, not a mathematical case.

| screen group | before | after |
|---|---|---|
| Pages with inline formulas (51 pages, en) | 102 overflows, widest 368 px | 0 |
| Wronskian workbench | 2 overflows (125 px en, 109 px fa) | 0 |
| Study library | 2 card-footer overflows (101 px en, 18 px fa) | 0 |
| Scan button, `de`/`es`/`fr` at 320 dp | 50 overflows | 0 |
| Math-input suffix, Russian at 320 dp | 6 overflows | 0 |
| Scan button, Russian at 390 dp, 1.0 | 21 overflows | 0 |
| Theorem catalogue pitfall header | 3 overflows | 0 |
| Six-catalogue sweep, all 219 indices, 320 dp/1.25 | see per-row evidence | 0 |
| Six-catalogue sweep, all 219 indices, 390 dp/1.0 | see per-row evidence | 0 |
| Inline formula scale ratio (1.25 vs 1.0) | 1.5625 | 1.25 |
| Flutter suite | 526 passed / 19 skipped | 529 passed / 19 skipped |

No widget test was deleted, skipped or weakened. The one test whose name
claimed 200% now asserts the real in-app ceiling and is joined by a raw-2.0
`SettingsPage` test (AN-029); the 200% product ceiling remains open.

## Maths-rendering and 200% campaign (2026-12-06)

This campaign raised the text-size ceiling from 125% to 200% (D-081) and
audited every formula path. The harnesses are widget-level: a formula is a
pass when `Math.tex` parses it, lays it out without a `RenderLine`/`RenderFlex`
error, and produces a non-empty box, in both text and display styles.

| corpus | size | before | after |
|---|---|---|---|
| Unique `$…$` formulas, six catalogues, inline style | 1,554 | 0 parse/layout failures | 0 |
| Catalogue sentences through `MathText`, `en`+`fa`, LTR+RTL, 1.25 and 2.0 | 2,629 | 0 failures | 0 |
| Static `ExView`/theorem formulas, text and display | 304 | 0 failures | 0 |
| Engine LaTeX from 107 default requests, both styles | 258 | 0 failures | 0 |
| Full-shell overflow sweep, 219 indices × 6 catalogues, 320 dp at 2.0 | 1,314 screens | 234 errors | 0 |
| Permanent key-screen matrix, 6 catalogues, 320 dp at 1.5 | 54 screens | not measured | 0 |
| `spokenMath` operator, fraction, root and degree labels | 12 assertions | 5 wrong labels | 0 |
| Fitted formulas with a full-size reading path at 320 dp/2.0 | 841 reduced | 0 of 841 | 841 of 841 |

The 234 before-errors split into 228 matrix-selector overflows (38 matrix pages
× 6 catalogues) and 6 settings `RangeError`s, BUG-036. The formula corpora
themselves never failed to parse, which is why the campaign's defects are
readability and accessibility defects, not equation-rendering defects. The
`spokenMath` fix (BUG-037), the monotone strip fix (BUG-038) and the enlargement
dialog (BUG-039) close them. `app/test/math_corpus_test.dart` keeps the whole
catalogue and theorem corpus as a permanent parse/layout guard (over 1,500
strings in both styles). No test was deleted, skipped or weakened.

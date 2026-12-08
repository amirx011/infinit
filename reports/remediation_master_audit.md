# Master audit remediation — status

Source plan: `infinit_lab_master_audit_remediation_plan.md` (owner copy).
This file records what is implemented, what was verified, and the two items
that are deliberately left open.

## Phase status

| Phase | Status | Notes |
|---|---|---|
| 0 | complete | 10/10 items. P0-06 now owns all scanner state in `ScannerContext`. |
| 1 | complete | 12/12 algebraic, series and scanner defects with regressions. |
| 2 | complete | 8/8 performance and parser-hardening items. |
| 3 | complete | 3/3 items; the C++ translation-unit split remains gradual. |
| 4 | complete | Fuzz modes, threads, TSan, oracle variables and the local audit. |
| 5 | 2/3 | README and `.gitignore` done; GitHub About is blocked by network. |

## Phase 0

- **P0-01** `Sym()` uses immutable function-local singletons; the mutable
  `unordered_map` cache is gone.
- **P0-02** Quadrature rules are built once (64/96-point) and published under a
  `std::shared_mutex`.
- **P0-03** `gamma(n)` rejects `n > 21` before the factorial loop.
- **P0-04** `intArg` validates JSON numbers; the derivative order is no longer
  clamped in the bridge, so the engine can answer `derivative_order`.
- **P0-05** `englishForEngineError()` bounds-checks the code index.
- **P0-06** `ScannerContext` owns the engine snapshot and its shared mutex, the
  review session and its mutex, the session counter, the stage, the
  cancellation flag and the validator. Legacy entry points wrap
  `defaultContext()`; `scanner_create` / `scanner_destroy` expose the handle.
  The opaque handle is not yet threaded through the per-call API, which the
  plan does not require.
- **P0-07** The camera lifecycle mutex guards start/stop and the worker join.
- **P0-08** `.ipro` loading validates counts, sizes and non-finite samples.
- **P0-09** EXIF arithmetic is 64-bit and dimensions are checked before decode.
- **P0-10** Structure building checks empty atoms and `children[]` bounds.

## Phase 1

All twelve items are in the tree with paired regression tests: trig branch
selection and `exp(x) = 0`, exact trigonometric values in Q3/Q4 and `ln(pi)`,
`fullTerms` in orthogonal series, the degenerate node classification, `WideInt`
rational comparison, `setFailure()`, trace branch merge, ink line indices,
segment ids/centroids, repair candidate order, power/limit/superscript
structure and the post-deskew binarizer.

## Phase 2

- `RealProgram` is compiled once per integrand.
- `ScalarEvaluator` reuses compiled programs in the series loops.
- Regexes are `static const`.
- The JSON parser rejects deep nesting, bad escapes and oversized numbers.
- The dead `bestSkew()` pass and the duplicate `Mul()` branch are removed.
- Trace allocation and traversal are linear.
- `scanner_read_with_overrides()` decodes, preprocesses and segments once.

## Phase 3

- `core/src/topic_common.hpp` holds the shared response, formatting and numeric
  helpers; topic units state their own zero threshold in a wrapper.
- `main.dart` lost the page-index table (`src/navigation/page_ids.dart`) and
  `widgets.dart` lost the reading primitives (`src/widgets/math_text.dart`);
  both are re-exported, so no caller changed.
- FFI pointers are freed in `finally`; the desktop camera handles `-1` and `-2`
  and frees the error string.
- Every `ScanResult` attaches a `NativeFinalizer` token; a discarded review page
  returns the native bitmap through `scanner_finalize_session`.
- `stb_impl.cpp` owns the implementations and `-w`; `image.cpp` compiles with
  `-Wall -Wextra`.

**Deferred:** splitting the 185–240 KB C++ units (`topics.cpp`, `ode.cpp`,
`linalg.cpp`, `geometry_proj.cpp`). The plan says "gradually"; the shared
helpers and the Dart splits are done, and moving a domain needs an internal
header plus a dispatcher change. It is mechanical, not behavioural.

**Deviation:** the JSON serializer keeps every top-level key, even when empty
or null. Omitting `solution`, `error_code`, `has_numeric`, `warnings` or
`functions` broke 11 oracle tests and changed the documented contract. Only
nested step/check extras remain conditional.

## Phase 4

- `fuzz_api.cpp`: `case 11` covers `solve`, `limit`, `continuity`, `series`,
  `partial`, `taylor`, `mvt`, `cauchy`, `lhopital`, `orthogonal`, `oblique`,
  `ode_trajectory` and topic requests; `--threads N` runs independent workers
  and disables the process-wide alarm; `--last-file` plus a pid-scoped default
  isolates reproduction files.
- `engine.py`: custom `x`/`y` names are escaped through derivative notation,
  differential forms and orthogonal verification; `_time_limit()` yields off
  the main thread; `oblique` is exported.
- Local audit: `cloud.cpp`, `glyphs.cpp` and `ndk_compat.cpp` have no unsafe
  text conversion or mutable static state. `inkproto.cpp` now bounds the entry,
  stroke and point counts with division, so a crafted header cannot overflow a
  32-bit size computation.

## Phase 5

- **P5-02** README geometry section rewritten: 39 workbenches by subject plus
  the implicit-surface, curve and parametric-surface viewer.
- **P5-03** `.gitignore` covers `scanner/build/` and `__pycache__/`; nothing is
  tracked.
- **P5-01 blocked:** `api.github.com` is unreachable from this host
  (`TLS handshake timeout`). Run once connectivity returns:

  ```bash
  gh repo edit amirx011/infinit \
    --description "Offline-first symbolic ODE, calculus and geometry workbench for Android, Linux and Windows" \
    --add-topic cpp17,flutter,symbolic-math,computer-algebra,differential-equations,opencv,offline-first
  ```

## Verification (2026-12-08)

| Check | Result |
|---|---|
| `ctest --test-dir core/build` (Release) | 270/270 pass |
| `ctest --test-dir core/build-asan` (ASan+UBSan) | 270/270 pass |
| `ctest --test-dir scanner/build` | 9/9 pass |
| `ctest --test-dir scanner/build-asan` (ASan+UBSan, leaks on) | 9/9 pass |
| `scripts/audit/fuzz_api.sh --seconds 5` | 425 iterations |
| `scripts/audit/fuzz_api.sh --seconds 5 --threads 4` | 1 585 iterations |
| TSan fuzz, 8 threads, 15 s, `halt_on_error=1` | 22 017 iterations, no report |
| `PYTHONPATH=python pytest -q python/tests` | 810 passed |
| `python3 python/tests/compare_cpp.py` | 68 pass, 1 skip, 0 fail |
| `flutter analyze --no-pub` | clean |
| `flutter test --no-pub` | 556 pass, 19 skip, 0 fail |
| Audit guards | all OK; `check_artifacts` warns about a stale local 1.0.9 APK |

## Commits

- `03d0e0b` core, scanner and FFI hardening (phases 0–3 partial)
- `b11d147` Dart modularization and scanner session finalizer
- `507dae3` fuzz and oracle gaps (phase 4)
- `6ad11dd` README geometry and 3D engine
- `c7a2b42` opaque scanner context (P0-06)

## Note on `core/src/linalg.cpp`

`core/src/linalg.cpp` is part of the P3-01 dedup: it now includes
`topic_common.hpp` and drops its local copies of `baseId`/`failCode`. The
owner confirmed the older "do not touch" note no longer applies, so the change
stays. Behaviour is unchanged and both the Release and ASan+UBSan cores pass.

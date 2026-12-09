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
| 5 | complete | 3/3 items. |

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

- **P5-01** Repository metadata is set: description
  "Offline-first symbolic ODE, calculus and geometry workbench for Android,
  Linux and Windows", homepage pointing at
  `https://github.com/amirx011/infinit/releases/latest`, and topics
  `cpp17`, `flutter`, `symbolic-math`, `computer-algebra`,
  `differential-equations`, `opencv`, `offline-first`.
- **P5-02** README geometry section rewritten: 39 workbenches by subject plus
  the implicit-surface, curve and parametric-surface viewer.
- **P5-03** `.gitignore` covers `scanner/build/` and `__pycache__/`; both are
  absent from `git ls-files`.

## Second review: Gemini remediation plans

Two follow-up reviews (core/scanner and Flutter) were applied item by item.
Every item was verified against HEAD before it was changed, and each fix landed
with a regression test that fails on the previous revision. Both plans were
written against an older snapshot, so items already present were left as they
were rather than re-applied.

| Plan phase | Commit | Scope |
|---|---|---|
| core/scanner 1 | `39f332e` | calculus branch cuts, parser precedence, factorisation, LaTeX text and ODE linearity |
| core/scanner 2 | `75f8949` | analysis windows, systems, numeric fallbacks, 3D curve/surface and implicit mesh |
| core/scanner 3 | `089bdbe` | image dimension guards, empty atom LaTeX, fuzz driver |
| Flutter 4 (P0) | `b147903` | scanner flow, matrix input, navigation and page routing |
| Flutter 5 (P1) | `bc8411a` | re-entrancy, plot snapshots, scanner boxes/lifecycle, solution plans, i18n key split |
| Flutter 6 (P2) | `5cfdddd` | write ordering, empty `ExView`, default language, tick mantissa, spoken math, reduce motion |

### Item-by-item audit (2026-12-09)

Both plans were re-read and every item checked against the tree, not against
the commit log. Part 1 (phases 0–3) is complete; the items already fixed on
HEAD by `03d0e0b`/`c7a2b42` were left alone, and the rest are in `39f332e`,
`75f8949` and `089bdbe`. Part 2 (phases 4–6) is complete except the four deviations
below. The audit also caught one Part 1 item that had been reported done but
was not: the RK4 loops still called `evalReal()` per sample. It is fixed in
`7b56e6f` (`PreparedReal`), with the numeric suites and the oracle unchanged.

Documented deviations:

1. **Flutter item 15 (navigation).** The Geometry/3D group and the range check
   (`_index <= kGeometryHomePage`) are in place. Cauchy (`17`) and Oblique
   (`21`) stay out of `_navSections`: `curriculum_nav_test` forbids them there.
   Both remain reachable from other pages (the Cauchy button and the envelope
   page's oblique trajectory) but not from Search or All Modules.
2. **Flutter item 41 (MathBlock delimiters).** `\left`/`\right` are still
   normalised in display blocks. Removing the normalisation makes
   flutter_math_fork 0.7.4 throw a layout assertion on `\left` inside a
   script-style fraction; the upstream bug is worse than the current spacing.
   The spoken-math half of the item (nested `\frac`, `\sqrt[n]{x}`) is done.
3. **Flutter item 4 (math input).** The preview parses inputs up to 100
   characters synchronously and sends longer ones through `solveAsync`. The
   reported freeze came from heavy inputs; short ones stay instant, and the
   `generation` counter, bracket balance and locale refresh are in place.
4. **Flutter item 28 (dependent variable).** N/A: the engine's dependent
   variable is always `y`; `result.variable` is the independent variable, so
   the hardcoded `y = ...` is already correct.

Deliberate decisions recorded during the second review:

- `curriculum_nav_test` still forbids the Cauchy and Oblique pages in
  `_navSections`; both stay reachable as secondary routes.
- `withoutExp` still rewrites `exp(x)^2` to `(e^x)^2` so a plot cannot read it
  as `e^(x^2)`.
- Charts now skip their isolate when graphs are switched off, which required
  reading settings after the first frame instead of in `initState`.
- The German matrix goldens moved with the English fallback: an untranslated
  language now shows English, not Persian.
- The optional Julia sidecar was removed; `ode_linear` and `ode_stiff` route
  only to the C++ core (`58db0df`).

## Verification (2026-12-09)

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
| `flutter test --no-pub` | 587 pass, 19 skip, 0 fail |
| Audit guards | all OK; `check_artifacts` warns about a stale local 1.0.9 APK |
| CI run `48254220090` (`1d88a72`) | all three jobs pass |

## CI golden drift (fixed)

CI had been red since 2026-12-02 only on the Flutter job. The golden harness
registered Noto Sans Mono from the Fedora package path
(`/usr/share/fonts/google-noto/...`); the Ubuntu runner has no such file, so
the monospace family fell through to a host fallback, every workbench golden
shifted by one text line (~905 px) and the matrix tests failed. The harness
now probes the Fedora, Debian/Ubuntu and generic Noto paths, and the Flutter
job installs `fonts-noto-core` so one of them exists. The goldens themselves
are untouched, so the local desktop still renders them byte for byte.

## Release 1.1.1 (2026-12-09)

`release.yml` was dispatched on `25b243b..ead0ccd`; the prepare job bumped the
version to `1.1.1+114`, committed `d66a079 Release 1.1.1` and tagged `v1.1.1`.
Run `48253693904` finished with all five jobs green (version and tag, Linux
bundle, Android APKs, Windows installer, publish).

Published assets on <https://github.com/amirx011/infinit/releases/tag/v1.1.1>:

| Asset | Size |
|---|---|
| `infinit-lab_1.1.1-1_amd64.deb` | 17.0 MB |
| `infinit-lab-1.1.1-1.x86_64.rpm` | 21.2 MB |
| `infinit-lab-1.1.1-linux-x64.tar.gz` | 21.3 MB |
| `infinit-lab-1.1.1-x86_64.AppImage` | 20.4 MB |
| `InfinitLab-1.1.1-Setup.exe` | 40.1 MB |
| `InfinitLab-windows-portable.zip` | 56.8 MB |
| `infinit-lab-1.1.1-android.apk` (universal) | 105.5 MB |
| `infinit-lab-1.1.1-android-arm64-v8a.apk` | 38.1 MB |
| `infinit-lab-1.1.1-android-armeabi-v7a.apk` | 32.4 MB |
| `infinit-lab-1.1.1-android-x86_64.apk` | 42.6 MB |
| `SHA256SUMS` | 917 B |

The tag sits on the release commit; `1d88a72` (test-harness only) follows it on
`main`. Shipping artifacts are unaffected by that commit, so no rebuild was
needed.

## Commits

- `03d0e0b` core, scanner and FFI hardening (phases 0–3 partial)
- `b11d147` Dart modularization and scanner session finalizer
- `507dae3` fuzz and oracle gaps (phase 4)
- `6ad11dd` README geometry and 3D engine
- `c7a2b42` opaque scanner context (P0-06)
- `d820ef2` linalg dedup confirmation note
- `1b2919f` drop the university framing from the Myket keywords
- `58db0df` remove the optional Julia sidecar
- `39f332e` Gemini core/scanner phase 1
- `b147903` Gemini Flutter phase 4 (P0)
- `75f8949` Gemini core/scanner phase 2
- `089bdbe` Gemini core/scanner phase 3
- `bc8411a` Gemini Flutter phase 5 (P1)
- `5cfdddd` Gemini Flutter phase 6 (P2)
- `7b56e6f` precompiled RK4 fields (Part 1 Phase 2)
- `8339237` domain plot label follows the solved variable
- `25ce092` English-prose budget after the integral title split
- `44c1016` second-review phase status
- `ead0ccd` item-by-item audit and its four deviations
- `1d88a72` mono golden font from any distro path (CI fix)

## Note on `core/src/linalg.cpp`

`core/src/linalg.cpp` is part of the P3-01 dedup: it now includes
`topic_common.hpp` and drops its local copies of `baseId`/`failCode`. The
owner confirmed the older "do not touch" note no longer applies, so the change
stays. Behaviour is unchanged and both the Release and ASan+UBSan cores pass.

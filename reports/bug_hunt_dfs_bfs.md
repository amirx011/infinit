# DFS/BFS bug hunt — shallow then deep

Date: 2026-12-07 · branch `main` at `cb8b43b` + this change

## 1. What was actually run

A small graph builder (`/tmp/opencode/graph_audit.py`, output kept in
`reports/bug_hunt_graph.json`) builds the repository's own dependency graph:

- **Nodes:** 407 C/C++/Dart/Python/shell files outside `.git`, build outputs,
  `third_party`, `mathrecog_research/.venv`, caches, `release/` and `dist/`.
- **Edges:** `#include "..."` for C/C++, `import`/`export`/`part` for Dart,
  `import`/`from` for Python, `source`/`.` for shell, resolved to real files.
- **Entry points:** `core/src/api.cpp`, `scanner/src/scanner_api.cpp`,
  `app/lib/main.dart`, the build/test scripts and both workflows.

**BFS** answers "what is reachable from an entry point and how shallow is it".
**DFS** answers "which chains are deep, which cycles exist, and which leaves no
test names". Then a literal token sweep looked for the usual crash and
silent-failure shapes (`stoi`, `.value()`, `reinterpret_cast`, raw `new`,
`assert`, division, `sqrt`, `catch (...)`), and every hit was read in context.

## 2. Shallow results

| metric | value |
|---|---|
| files in the graph | 407 |
| reachable from an entry point | 109 |
| max BFS depth | 3 |
| max DFS depth | 8 (`app/lib/src/native_engine.dart`) |
| import/include cycles | 5 (all Dart, see below) |

The five cycles are ordinary Dart library cycles, not state bugs:

`calc_widgets ↔ widgets`, `charts ↔ widgets`, `i18n/sentence ↔ widgets`,
`scanner/board ↔ widgets`, `scanner/camera_page ↔ scan_flow`.

The 298 unreachable files are mostly expected: translation units that nothing
`#include`s (for example `scanner/src/image.cpp` is reached through its header,
not its source), packaging and install scripts, the research harness, and
platform runners. They were not dismissed; the leaf list was read directly.

**Leaves that no test names** (the highest-value DFS targets):

`scripts/common/run_tests.sh`, `core/src/step_hints.hpp`,
`app/lib/src/scanner/prototype_store.dart`, `scripts/linux/build_linux.sh`,
`app/lib/src/tool_links.dart`, `app/lib/src/scanner/perspective.dart`,
`app/lib/src/julia_bridge.dart`, `scripts/android/build_android.sh`,
`app/lib/src/scanner/board_store.dart`.

`step_hints`, `tool_links` and the build scripts are data/glue and were read:
no defect. `prototype_store`, `board_store` and `perspective` produced the real
findings below. `julia_bridge` was read end to end (process lifetime, pending
completers, timeouts) and showed no defect.

## 3. Shallow token sweep — verdicts

| pattern | hits | verdict |
|---|---|---|
| `std::stoi/stod` | 12 | all either wrapped in `try/catch` or fed by a validated digit string; the C ABI wraps every entry in `try/catch` |
| `.value()` | 1 | guarded by the parser's success check |
| `reinterpret_cast` | 5 | reading length-prefixed bytes from an already bounds-checked buffer |
| raw `new` | 47 | owned by RAII containers or freed on the same path |
| `assert(` | 0 in `core/`, `scanner/` | — |
| `sqrt(` | 83 | no negative-domain path found; the calculus/linalg oracles cover these |
| `catch (...)` | 19 | error-to-JSON boundaries; one `parseList` returns an empty list, which its caller rejects with `need_two_coefficients` |
| TODO/FIXME | 0 in source | — |

No shallow finding was a bug on its own; the sweep only chose where to DFS.

## 4. Deep findings (fixed here)

| id | where | defect | severity |
|---|---|---|---|
| BUG-048 | `app/lib/src/scanner/board_store.dart` + `MainActivity.kt` | Android board autosave called `load_board`/`save_board`/`clear_board`, which the native side never handled; the store swallowed `notImplemented`, so the board was blank after every restart | S2 data loss |
| BUG-049 | `app/lib/src/scanner/prototype_store.dart` | the ink bank used `ink_samples` while Android handles `load_ink_samples`/`save_ink_samples`/`clear_ink_samples`; calibration was lost on restart | S2 data loss |
| BUG-050 | `app/lib/src/scanner/board.dart` | `dispose()` cancelled the 700 ms autosave timer without flushing; leaving the board immediately dropped the last stroke | S3 |
| BUG-051 | `app/lib/src/scanner/perspective.dart` | a self-intersecting (bow-tie) crop was warped through the line at infinity into a folded image; the sampler had no non-finite guard | S3 |
| BUG-052 | `scripts/linux/install_linux.sh`, `scripts/android/verify_apk_signature.sh`, `docs/android-emulator.md` | four `infinit-lab-1.0.9` example names survived the 1.1.0 bump and made `check_versions.sh` fail | S3 guard |
| BUG-053 | `app/lib/main.dart`, `app/lib/src/scanner/scan_flow.dart` | deleting the standalone scanner page removed the only `infinit/import` Dart handler, so the Linux/Windows runners' `drop` call had no listener and Ctrl+V never called `paste`; desktop import was silently dead | S2 feature regression |

Regression tests: `app/test/scanner_persistence_test.dart` (3),
`app/test/perspective_test.dart` (2), one new case in
`app/test/board_test.dart`, six cases in `app/test/desktop_import_test.dart`,
one desktop case in `app/test/scan_flow_test.dart`, and
`app/test/desktop_import_flow_test.dart`. The board-dispose, perspective and
full-app drop tests were run against the relevant pre-fix code and fail there
(the drop test has no handler and no review route to find).

## 5. Deep oracle runs (no bug found)

The repository's own property harnesses were run against the built core, not
against the engine's own text:

| harness | result |
|---|---|
| `linalg_hunt.py --cases 200` | every one of 32 workbenches 200/200; edge cases 25/25 |
| `geometry_hunt.py --clip 80 --hull 80` | clip 79/79, hull 80/80, mesh 0 failures, global surface 0 failures |
| `calculus_hunt.py` | 17 features at 1000/1000; derivative 999/1000, the one miss is the documented `integer_overflow` range limit (a guard, not a wrong answer) |
| `topic_hunt.py` | every topic 200/200 |
| `ode_corpus.py` | 406 cases classified |
| `robustness.py determinism` | 127 cases, 0 mismatches |
| `robustness.py parity` | 127 cases, 0 math and 0 text differences |
| `robustness.py timeouts` | 25 cases, 0 problems, 1 slow informational (chaos, 3.55 s) |
| `fuzz_api.sh --seconds 30` | 1400 iterations, no crash or hang |

## 6. Verification of this change

- `flutter test --no-pub` — **553 passed, 19 skipped, 0 failed**.
- `flutter analyze --no-pub` — no issues.
- `gen_app_version.sh --check` — `1.1.0+113 is in sync`.
- All eight audit guards exit 0, including `check_versions` after BUG-052.

The Android Kotlin change was not compiled on this host (no Android SDK/NDK
build in this session); it mirrors the existing sample-bank handlers exactly
and is exercised by the Dart channel test, but the Gradle compile is left to
CI. This is the one part of the fix that is verified by inspection and by the
method-name contract, not by a local Android build.

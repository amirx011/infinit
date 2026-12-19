State: M1 — 2026-12-19. Baseline gates are measured in `docs/STATUS.md`. Working tree has:
`app/integration_test/support/journey_harness.dart` (new, compiles with no errors/warnings),
`scripts/common/run_journeys.sh` (new, fails until `journeys_test.dart` exists),
the `det(<matrix literal>)` routing fix in `app/lib/src/features/notebook/data/kernel_client.dart`
with its regression in `app/test/native_engine_test.dart` (40/40 passed), `.gitignore`,
`docs/ROADMAP.md`, `docs/STATUS.md`, `docs/plans/assistant.md`, and this handoff.
Temporary probes were removed. `app/integration_test/journeys_test.dart` does not exist yet;
`reports/m1/journeys/` has not been produced. Do not commit `app/pubspec.lock`.
Next: write `app/integration_test/journeys_test.dart` for J1–J9 (persist small increments early),
then run `FLUTTER_BIN=/home/RooTx/flutter/bin/flutter ./scripts/common/run_journeys.sh linux`,
iterate, then run `FLUTTER_BIN=/home/RooTx/flutter/bin/flutter ./scripts/common/run_journeys.sh android`
on `emulator-5554` and verify pulled PNGs under `reports/m1/journeys/`.
Done when: J1–J9 PASS on Linux and Android emulator (infinit_ui36 / emulator-5554), one PNG per
journey under `reports/m1/journeys/`, `./scripts/run_tests.sh` all gates green, `docs/STATUS.md`
updated with dated measured results, temporary probes absent, logical changes committed.

Relevant files:
- `app/integration_test/support/journey_harness.dart` — `journeyShotKey`, `captureJourneyShot`
  (prints path for runner), `waitForFinder`/`waitForTrue`, `JourneyFileSelector` (file_selector
  mock), `JourneySettingsChannelMock` (`ir.infinit/settings`), `plainLinearPngBytes()`
  (393×95 PNG, expected `3x+5=2x-7`), `loadJourneyFonts`.
- `scripts/common/run_journeys.sh` — parses `JOURNEY <n> SHOT <path>` and
  `JOURNEY <n> PASS|FAIL`; Android pulls PNGs with `run-as ir.infinit cat`; log at
  `reports/m1/journeys/{linux,android}_run.log`.
- `app/lib/main.dart` + `app/lib/app/shell/home.dart` — `InfinitApp(settings, notebookStore)`,
  home notebook key `home-notebook`, home actions: scan camera, write, upload gallery, settings,
  back via `Icons.arrow_back_rounded` (`ui.back`).
- `app/lib/src/features/notebook/` — `notebook_page.dart` (toolbar, Run all, add cell, file menu
  `ui.notebook_file` Save/Save As/Open/New/Import/Export, cell menu `Icons.more_vert_rounded`),
  `controller/notebook_workspace.dart` (`appendSeed`, autosave 900 ms, `replaceDocument`),
  `data/notebook_store.dart` (`infinit.notebook-store/1`, `infinit.notebook/1` export),
  `widgets/notebook_result_view.dart` (`Steps (N)` toggle `ui.notebook_steps`).
- `app/lib/src/features/settings/pages/settings_page.dart` — theme tiles `ui.system_mode` /
  `ui.light_mode` / `ui.dark_mode`, typography `ui.small`/`ui.normal`/`ui.large`/`ui.extra_large`,
  language dropdown key `locale-<code>`; live updates via `AppSettings` ListenableBuilder.
- `app/lib/src/features/scanner/` — `camera/camera_page.dart` (channel `ir.infinit/camera`,
  `showScanConfirm`), `flow/scan_confirm.dart` (sheet with Insert/Review/Retake; Insert is
  `scan.confirm.insert`, title `scan.confirm.title`), `flow/scan_flow_page.dart` (supports
  `debugResult`, `initialReading`, `allowCrop`; `Use this` = `scan.action.use`; never inserts
  before `_use`), `flow/scan_entry.dart` (gallery path via file selector → `ScanFlowPage`).
- `docs/ROADMAP.md` (§M1), `docs/STATUS.md`, `~/.agents/skills/infinit-lab-skill/SKILL.md` (§0.2/§3).

Measured probe results (2026-12-19, Linux, `LD_LIBRARY_PATH=core/build/lib:scanner/third_party/onnxruntime/lib`):
- `limit(sin(x)/x, x->0)`: ok, verified, solution `1`, 5 steps:
  `[ode.t.expression_and_limit_point, ode.t.left_limit, ode.t.right_limit, ode.t.result, ode.t.limit_laws]`,
  checks `[:true]`.
- `log(100, 10)` → `2`; `ln(e^3)` → `3` (both `calc_kernel/2`, `simplify`, 0 steps, verified).
  `log(100, 10)=x` gives `-x + ln(100)/ln(10)` with `exact.unsupported_equation`; use the
  direct calls, not equations. `ln(e^3)=x` gives root `3`, 1 step.
- `det([[1,2,3],[4,5,6],[7,8,10]])` via `NativeKernelClient.evaluate`: ok, action `matrix`,
  result `det(A) = -3`, 5 steps:
  `[step.title.write_the_matrix, step.title.eliminate ×3, step.title.compute_the_determinant]`,
  checks `[:true]`. `det([[1,2],[3,4]])` → `det(A) = -2`, 3 steps.
- `y'' - 10y' + 25y = 2sin(x)+cos(x)` via `NativeEngine.solveOdeAsync`: ok, verified,
  method `undetermined_coefficients`, type `linear_cc`, solution
  `19/338*sin(x) + 11/169*cos(x) + C*e^(5*x) + C2*x*e^(5*x)`, 12 steps including
  `ode.t.forcing_ansatz`, `step.title.write_the_system`, `ode.t.solve_coefficients`,
  `step.title.particular_solution` (the ansatz/system/solve/particular block repeats twice),
  `checks=[:true]`. Notebook cell `y'' - 3y' + 2y = exp(x)` gives
  `C2*e^(2*x) + e^x*(C - x)` with 8 steps. `integral(x^2, x, 0, 1)` → `1/3`, 2 steps.

Journey implementation notes:
- Use `IntegrationTestWidgetsFlutterBinding.ensureInitialized()`, load `I18n.instance`, call
  `loadJourneyFonts()`; inject `AppSettings(persistence: MemorySettingsPersistence())` and custom
  `NotebookStore(FileNotebookStorage(file: tempFile))` for reload (J6). Wait for autosave >900 ms
  or explicit Save before rebuilding a fresh `InfinitApp`/store.
- Set `tester.view.physicalSize`/`devicePixelRatio` explicitly (phone size works; notebook uses
  narrow toolbar below 560 logical px). Wrap the app in `RepaintBoundary(key: journeyShotKey)`.
- Native async calls need `tester.runAsync`/`waitForFinder`/`waitForTrue`; don't rely on fixed
  pump.
- J7 deterministic path decision still open: gallery route requires crop confirmation on
  `ScanFlowPage`; camera route on Linux uses desktop FFI, Android uses `ir.infinit/camera`
  channel mock. A deterministic route can use `ScanFlowPage`/`showScanConfirm` directly or mock
  the camera channel on Android; must prove the active cell changes only after tapping
  `scan.confirm.insert` (not before) and capture a screenshot.
- J6: export uses `file_selector` on desktop and `ir.infinit/settings` (`files_dir`/`save_export`)
  on Android; `JourneyFileSelector` stubs both; test Markdown/JSON/TXT export and re-import.
- J8: open a module page, push another page/nested page, press header back and assert previous
  page remains (not home). J9: change theme/language/typography in Settings and verify live
  rebuild without restart.

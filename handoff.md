State: M1 — 2026-12-19. Working tree clean at `3c051d36`
(`docs(m1): record journey prep state and update handoff`); no uncommitted changes.

Done and committed:
- `aa03bd32` — `app/integration_test/support/journey_harness.dart` (compiles clean) and
  `scripts/common/run_journeys.sh` (runner parses `JOURNEY <n> SHOT <path>` /
  `JOURNEY <n> PASS|FAIL`, pulls Android PNGs with `run-as ir.infinit cat`, logs to
  `reports/m1/journeys/{linux,android}_run.log`). Temporary probes removed.
- `accb76bb` — `det(<matrix literal>)` routed through determinant topic in
  `app/lib/src/features/notebook/data/kernel_client.dart`, regression added in
  `app/test/native_engine_test.dart` (`flutter test --no-pub test/native_engine_test.dart`
  passed 40/40 on Linux, 2026-12-19).
- `3c051d36` — handoff/status/roadmap notes, `.gitignore`.
- Android emulator `emulator-5554` was attached and confirmed `device`; `/dev/video0` and
  `/dev/video1` exist on the Linux host.

Not done:
- `app/integration_test/journeys_test.dart` does not exist yet, so
  `run_journeys.sh` fails until it is written.
- `reports/m1/journeys/` has not been produced.
- M1 acceptance tracker in `docs/STATUS.md` still shows the old baseline/working-tree
  wording; refresh it with dated measurements after the runs.

Next:
1. Write `app/integration_test/journeys_test.dart` for J1–J9 (persist small increments
   early with logical commits).
2. Run `FLUTTER_BIN=/home/RooTx/flutter/bin/flutter ./scripts/common/run_journeys.sh linux`
   and iterate to PASS.
3. Run `FLUTTER_BIN=/home/RooTx/flutter/bin/flutter ./scripts/common/run_journeys.sh android`
   on `emulator-5554` and verify pulled PNGs under `reports/m1/journeys/`.
4. Run `./scripts/run_tests.sh`; verify all gates green, no temporary probes, and do not
   commit `app/pubspec.lock`.

Done when: J1–J9 PASS on Linux and Android emulator (`emulator-5554`), one PNG per
journey under `reports/m1/journeys/`, `./scripts/run_tests.sh` all gates green,
`docs/STATUS.md` updated with dated measured results, temporary probes absent, logical
changes committed.

Relevant files:
- `app/integration_test/support/journey_harness.dart` — `journeyShotKey`, `captureJourneyShot`
  (prints path for runner), `waitForFinder`/`waitForFinderGone`/`waitForTrue`, `journeyPump`,
  `JourneyFileSelector` (file_selector mock), `JourneySettingsChannelMock`
  (`ir.infinit/settings`), `plainLinearPngBytes()` (393×95 PNG matching
  `scanner/samples/plain_linear.png`, expected `3x+5=2x-7`), `resolveAppFilesDir`,
  `loadJourneyFonts`.
- `scripts/common/run_journeys.sh` — journey runner; clears `j*.png` at start, sets
  `INFINIT_JOURNEY_SHOT_DIR` on Linux; Android stores shots under app `files_dir/journeys`.
- `app/lib/main.dart` + `app/lib/app/shell/home.dart` — `InfinitApp(settings, notebookStore)`;
  `HomeScreen` renders `NotebookPage` with key `home-notebook`; route indices
  (settings=22, `kNotebookPage`, calculus/DE homes); `_scanFromHome` uses
  `ScanSource.camera`/`ink`/`gallery`; header back icon `Icons.arrow_back_rounded`.
- `app/lib/src/features/notebook/pages/notebook_page.dart` — toolbar Run all
  (`ui.notebook_run_all`), Add cell (`ui.notebook_add_cell`), file menu tooltip
  `ui.notebook_file` (Save/Save As/Open/New/Import/Export/Export Markdown/Export JSON),
  `ui.notebook_import`; accepts `workspace`, `store`, `engine`, `client`, `initial`.
- `app/lib/src/features/notebook/controller/notebook_workspace.dart` — shared
  workspace/controller, `appendSeed`, 900 ms autosave, `replaceDocument`.
- `app/lib/src/features/notebook/data/notebook_store.dart` — `FileNotebookStorage`,
  `MemoryNotebookStorage`, `NotebookStore.save`/`autosave`/`export`/`import`.
- `app/lib/src/features/notebook/widgets/notebook_cell_card.dart` — cell `TextField`,
  evaluate tooltip `ui.editor_evaluate`, cell menu `Icons.more_vert_rounded`, download
  text/md/json actions (`ui.cell_download_txt`, etc.).
- `app/lib/src/features/notebook/widgets/notebook_result_view.dart` — result badges/math,
  steps toggle `ui.notebook_steps`, `_KernelSteps` localized step titles/notes.
- `app/lib/src/features/notebook/data/kernel_client.dart` — `NativeKernelClient.evaluate`,
  matrix vs call routing, result parsing.
- `app/lib/src/features/scanner/flow/scan_entry.dart` — `scanExpression`, `ScanSource` enum,
  gallery via `openFile` → `ScanFlowPage`; camera pushes `CameraScanPage`.
- `app/lib/src/features/scanner/flow/scan_flow_page.dart` — `ScanFlowPage(debugResult,
  initialReading, allowCrop)`; crop/result stages; `Use this` key `scan.action.use`;
  never inserts before `_use`.
- `app/lib/src/features/scanner/flow/scan_confirm.dart` — `showScanConfirm`,
  `ScanConfirmAction` (Insert key `scan.confirm.insert`, Review/Retake, title
  `scan.confirm.title`, hint/failed/unsure keys).
- `app/lib/src/features/settings/pages/settings_page.dart` — theme tiles `ui.system_mode` /
  `ui.light_mode` / `ui.dark_mode`, typography `ui.small`/`ui.normal`/`ui.large`/
  `ui.extra_large`, language dropdown key `locale-<code>`; live updates via
  `AppSettings` ListenableBuilder in `InfinitApp`.
- `app/lib/src/features/settings/settings_store.dart` — `AppSettings`,
  `MemorySettingsPersistence`.
- `docs/ROADMAP.md` (§M1), `docs/STATUS.md`, `~/.agents/skills/infinit-lab-skill/SKILL.md`
  (§0.2/§3).

Journey implementation decisions / notes:
- Setup: `IntegrationTestWidgetsFlutterBinding.ensureInitialized()`, load
  `I18n.instance`, `await loadJourneyFonts()`, set explicit
  `tester.view.physicalSize`/`devicePixelRatio` (phone viewport; notebook uses narrow
  toolbar below 560 logical px), wrap app in `RepaintBoundary(key: journeyShotKey)`,
  inject `AppSettings(persistence: MemorySettingsPersistence())` and
  `NotebookStore(FileNotebookStorage(file: tempFile))`.
- Each journey must catch failures per journey and print `JOURNEY <n> PASS|FAIL` so the
  runner records all 1–9; `captureJourneyShot(tester, 'j<n>-...')` prints
  `JOURNEY <n> SHOT <path>`. Screenshots must go to `INFINIT_JOURNEY_SHOT_DIR` on Linux.
- Native async work needs `tester.runAsync` plus `waitForFinder`/`waitForTrue`, not fixed
  pumps.
- J6 reload: let the 900 ms autosave complete or explicitly Save before rebuilding
  `InfinitApp` with a fresh `NotebookStore(FileNotebookStorage(file: tempFile))`; assert
  cells/results survive. Export Markdown/JSON/TXT via file menu and cell menu, verify
  files; re-import exported JSON via `ui.notebook_import` +
  `JourneyFileSelector.setOpenFile`. Exports use `file_selector` on desktop and
  `ir.infinit/settings` (`files_dir` + `save_export`) on Android — stub both with
  `JourneyFileSelector` and `JourneySettingsChannelMock`.
- J7: drive the real scan entry route deterministically (`scanExpression` → gallery
  `ScanSource.gallery` or camera channel mock → `ScanFlowPage` crop →
  confirm/result); assert the active cell is unchanged until the Insert action
  (`scan.confirm.insert`) or `scan.action.use` confirms, never before.
- J8: open a module page (Calculus home via drawer, Taylor & Maclaurin via search
  palette), press header back (`Icons.arrow_back_rounded`), assert previous page remains
  (not `infinit` home).
- J9: open Settings (route 22 or settings icon), change dark/light theme, typography
  (`ui.large`), language dropdown to Persian, verify live `MaterialApp`
  `textScaler`/locale/theme without restart.

Measured probe results (2026-12-19, Linux,
`LD_LIBRARY_PATH=core/build/lib:scanner/third_party/onnxruntime/lib`):
- `limit(sin(x)/x, x->0)`: ok, verified, solution `1`, 5 steps:
  `[ode.t.expression_and_limit_point, ode.t.left_limit, ode.t.right_limit, ode.t.result, ode.t.limit_laws]`,
  checks `[:true]`.
- `log(100, 10)` → `2`; `ln(e^3)` → `3` (both `calc_kernel/2`, `simplify`, 0 steps,
  verified). `log(100, 10)=x` gives `-x + ln(100)/ln(10)` with
  `exact.unsupported_equation`; use the direct calls, not equations. `ln(e^3)=x` gives
  root `3`, 1 step.
- `det([[1,2,3],[4,5,6],[7,8,10]])` via `NativeKernelClient.evaluate`: ok, action
  `matrix`, result `det(A) = -3`, 5 steps:
  `[step.title.write_the_matrix, step.title.eliminate ×3, step.title.compute_the_determinant]`,
  checks `[:true]`. `det([[1,2],[3,4]])` → `det(A) = -2`, 3 steps.
- `y'' - 10y' + 25y = 2sin(x)+cos(x)` via `NativeEngine.solveOdeAsync`: ok, verified,
  method `undetermined_coefficients`, type `linear_cc`, solution
  `19/338*sin(x) + 11/169*cos(x) + C*e^(5*x) + C2*x*e^(5*x)`, 12 steps including
  `ode.t.forcing_ansatz`, `step.title.write_the_system`, `ode.t.solve_coefficients`,
  `step.title.particular_solution` (the ansatz/system/solve/particular block repeats
  twice), `checks=[:true]`. Notebook cell `y'' - 3y' + 2y = exp(x)` gives
  `C2*e^(2*x) + e^x*(C - x)` with 8 steps. `integral(x^2, x, 0, 1)` → `1/3`, 2 steps.

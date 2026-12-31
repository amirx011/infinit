# Scanner and camera contracts

Reference material for the scanner and camera; read it before changing that
area. The test gates in `SKILL.md` sections 5 and 11 still apply. The scanner
is a second product inside the same library with its own hard rules; changing
the engine must not break them.

## Engine

- One recognizer since the 2026-12 classical-to-neural replacement: an INT8
  ONNX encoder + decoder (`scanner/src/onnx_engine.*`), a byte-level
  detokeniser (`tokenizer.*`) and `core/src/foundation/presentation/latex_doc.cpp`.
  The classical template pipeline, glyph bank and `scan_debug` are gone; no classical fallback.
- Weights (`encoder_model.onnx`, `decoder_model.onnx`, about 31 MB) stay out of
  git. `scripts/common/fetch_scanner_model.sh` downloads and SHA-256-verifies them;
  `INFINIT_RECOGNIZER=1` stages them (Android by default); without weights the
  reader reports unavailable, never silently falling back.
- Photos and ink share one path: decode (stb_image, EXIF) -> 384x384 model
  input -> encoder/decoder -> LaTeX -> `latexToDocument` (kind + parts). Ink
  strokes render to a clean canvas first.
- C ABI: `scanner_model_load`, `scanner_read` (neural), `scanner_read_ink`,
  `scanner_cancel`, `scanner_stage`. Top-K alternatives carry converted `kind`
  and `parts`; legacy per-glyph session entry points are safe stubs.
- A reading runs in a background isolate (`Isolate.run`), never on the UI
  thread.

## Accuracy gate (measured, dated; do not generalise)

Measured in 2026-12 on the committed corpus:

- C++ INT8 path: 48/48 exact; end to end through Dart: 36/36.
- Android `SM_A175F` (arm64-v8a): 36/36 exact, about 0.77 s per reading.
- Converter round trip: 324/324.

The corpus is small and synthetic. Never claim 90-100 % on arbitrary
handwritten pages; do not generalise these numbers. Known gaps: no
`past_key_values` cache (latency only), and a Windows release built without
`INFINIT_RECOGNIZER=1` ships no reader; verify the build before claiming it.

Benchmark command (from the repo root; needs the ONNX Runtime on the loader
path):

```bash
LD_LIBRARY_PATH=scanner/third_party/onnxruntime/lib \
  python3 scanner/tools/run_corpus.py --report /tmp/opencode/scanner-corpus.md
```

## Where the scanner lives in the UI

- Scan is entered from Home (`solve-action-scan`) and the notebook overflow
  (Scan/Handwrite); expression fields and workbenches no longer carry per-field
  scan buttons. Do not restore `ScanFieldButton` on every field.
- The standalone "اسکنر ریاضی" page was removed (drawer index 200, `case 200`,
  `scanner_page.dart`, its test). `ScannerLabPage` remains for diagnostics only.
- Matrices use the rows × columns grid (`matrix_input.dart`), never `;`/`,`
  text entry.
- The source sheet offers Camera only on Android; gallery, handwriting and
  typing work everywhere, and desktop adds paste. `scanExpression` treats a
  `ScanSource.camera` request off Android as no preset source and opens the
  sheet, so Home/notebook Scan still work on desktop.

## Dart scan UI guards

- Manual-entry confirmation (`Use`/Enter) submits only text that currently
  passed parser validation; stale validation responses are ignored when the
  field changes or clears during the debounce/validation.
- Crop rotate and brightness/contrast adjust share one page-level busy lock;
  failures return to a recoverable crop/error stage and hide `Crop again` when
  `allowCrop` is false.
- Board export snapshots revision/ink geometry before rasterizing, guards
  duplicate pops, repairs malformed drafts without losing valid ink, and keeps
  typed-symbol undo/redo coordinates in sync across board resizes.
- Camera start validates platform response types, stops preview on invalid
  textures/unexpected errors, and closing a shared fullscreen camera keeps the
  inline camera controls alive.
- Desktop drop-import only removes runner-created paste temp files, never a
  user-dropped path whose name contains a paste marker.
- Matrix paste rejects oversized blocks without shrinking the current grid;
  cell edits accept comma and Arabic comma separators. Regression tests live in
  `app/test/audit_regressions_test.dart` and `app/test/scan_flow_test.dart`.

## Camera: Android-only in-app Camera2

- Android: Camera2 + `SurfaceProducer` texture, channel `ir.infinit/camera`
  (`previewStart`, `previewCapture`, `previewZoom`, `previewTorch`,
  `previewFocus`, `previewStop`). No `ACTION_IMAGE_CAPTURE`, no FileProvider.
- Linux/Windows have no in-app camera: `CameraScanPage` talks only to the
  Android channel, Camera hides off Android, and desktop scans via photo,
  handwriting board or typed input.
- The shared `camera.dart` system-camera shim, the `capturePhoto` channel and
  the desktop OpenCV/`desktop_camera.dart` feed were removed. The app must
  never leave itself for a photo and desktop builds link no OpenCV.
- The C ABI has no camera entry points; `scanner_camera_*` and
  `scanner/src/camera.{hpp,cpp}` were removed with the desktop camera.
- Shutter flow: capture -> `ScannerEngine.read` -> **confirmation card**
  (`scan_confirm.dart`) -> `Insert` / `Review` / `Retake`. Nothing reaches the
  field before `Insert`.
- A reading is "sure" only when `status == 'ok'`, `parseValid != false`,
  confidence `>= 0.55` and the text has no `?`. A weak reading leads with
  `Review`; a failed reading hides `Insert` and offers `Review` only. A correct
  reading can score about 0.665; do not raise it to review's 0.80.
- `Review` pushes the normal `ScanFlowPage`; cancelling it returns to the card,
  and `Retake` inside review keeps the camera open. A matrix reading inserts
  `parts['matrix']`, not the parser text.
- If Android reports no camera, a permission denial or a failed start, the
  camera page shows "camera unavailable" with a retry; the source sheet,
  gallery, handwriting and typing still work.

## Build dependencies and packaging

- The scanner has no OpenCV, `videoio` or `imgcodecs` dependency. Neither
  `scanner/CMakeLists.txt` nor `core/CMakeLists.txt` probes or links OpenCV;
  there is no `ODE_SCANNER_VIDEO` option and no camera C++ source.
- Android uses Camera2 inside the app and never links OpenCV. Image decode,
  EXIF orientation and resizing are hand-written over `stb_image`.
- Windows and Linux releases ship no OpenCV DLLs or system OpenCV libraries;
  desktop scanning is photo and handwriting only. `build_windows.ps1` bundles
  only the engine, ONNX Runtime (when the recognizer is enabled) and the
  optional assistant runtime.

## Tests that pin the scanner

```bash
ctest --test-dir core/build --output-on-failure
ctest --test-dir scanner/build --output-on-failure
(cd app && flutter analyze --no-pub && flutter test --no-pub)
python3 -m pytest python/tests/test_i18n_guard.py python/tests/test_i18n_tools.py -q
```

- `app/test/camera_page_test.dart` drives the Android Camera2 platform channel.
- `app/test/scan_confirm_test.dart` pins insert/review/retake, the weak-reading
  order and the no-reading state.
- `app/test/scan_flow_test.dart` expects the camera source on Android and its
  absence on desktop (with paste offered there instead).
- `app/test/domain_layout_test.dart` pins the domain roots, rejects the
  retired flat folders, resolves every relative import/export/`part`, and
  checks that `models.dart` stays an export barrel.
- Every new `scan.confirm.*` key goes into all 6 locale files; retired scan
  keys are removed from all six catalogues.


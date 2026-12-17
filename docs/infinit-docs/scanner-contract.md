# Scanner and camera contracts (archive)

Moved out of the engineering skill on 2026-12-17. Reference material, not the day-to-day rule set.

### 3.9 Scanner and camera contracts

The scanner is a second product inside the same library. It has its own hard
rules; changing the engine must not break them.

**Engine**

- One recognizer since the 2026-12 classical-to-neural replacement: an INT8
  ONNX encoder + decoder (`scanner/src/onnx_engine.*`), a byte-level
  detokeniser (`tokenizer.*`) and the deterministic converter in
  `core/src/foundation/presentation/latex_doc.cpp`. The classical template pipeline, the glyph bank and
  `scan_debug` were deleted; there is no classical fallback.
- Weights (`encoder_model.onnx`, `decoder_model.onnx`, about 31 MB) stay out of
  git. `scripts/common/fetch_scanner_model.sh` downloads and SHA-256-verifies them;
  local and release builds stage them with `INFINIT_RECOGNIZER=1` (Android
  stages the model by default). A build without weights reports the reader as
  unavailable; it does not silently fall back.
- Photos and ink share one path: decode (stb_image, EXIF) -> 384x384 model
  input -> encoder/decoder -> LaTeX -> `latexToDocument` (kind + parts). Ink
  strokes render to a clean canvas first.
- C ABI: `scanner_model_load`, `scanner_read` (neural), `scanner_read_ink`,
  `scanner_cancel`, `scanner_stage`. Top-K alternatives carry their converted
  `kind` and `parts`. The legacy session/prototype entry points are safe stubs,
  not a working per-glyph correction session.
- A reading runs in a background isolate (`Isolate.run`), never on the UI
  thread.

**Accuracy gate (measured, dated; do not generalise)**

Measured in 2026-12 on the committed corpus:

- C++ INT8 path: 48/48 exact; end to end through Dart: 36/36.
- Android `SM_A175F` (arm64-v8a): 36/36 exact, about 0.77 s per reading.
- Converter round trip: 324/324; the core suite is 277/277 with ONNX enabled.

The corpus is small and synthetic. The product must not claim 90-100 % on
arbitrary handwritten pages; do not turn these numbers into such a claim. Known
gaps: the decoder has no `past_key_values` cache (latency only), and a Windows
release built without `INFINIT_RECOGNIZER=1` ships with no reader. Check
`reports/scanner_v2_completion.md` before claiming a Windows scanner.

Benchmark command (from the repo root; needs the ONNX Runtime on the loader
path):

```bash
LD_LIBRARY_PATH=scanner/third_party/onnxruntime/lib \
  python3 scanner/tools/run_corpus.py --report /tmp/opencode/scanner-corpus.md
```

**Where the scanner lives in the UI**

- Every expression field gets the scanner. `ScanFieldButton` is a labelled
  accent chip; it stays an `IconButton` because an `OutlinedButton.icon` inside
  `suffixIcon` produced thousands of "Invisible SemanticsNodes" test failures.
- The standalone "اسکنر ریاضی" page was removed (drawer index 200, `case 200`,
  `scanner_page.dart`, its test). `ScannerLabPage` remains for diagnostics only.
- Matrices use the rows × columns grid (`matrix_input.dart`), never `;`/`,`
  text entry.
- The source sheet offers camera, gallery, handwriting board and type. Do not
  gate the camera option on `Platform.isAndroid`: the library reports support
  at runtime, and desktop has a real in-app camera too.

**Camera: in-app on every platform**

- Android: Camera2 + `SurfaceProducer` texture, channel `ir.infinit/camera`
  (`previewStart`, `previewCapture`, `previewZoom`, `previewTorch`,
  `previewFocus`, `previewStop`). No `ACTION_IMAGE_CAPTURE`, no FileProvider.
- Linux/Windows: the scanner library owns an OpenCV `videoio` grab thread and
  the app polls its newest JPEG frame (`DesktopCamera` in
  `app/lib/src/features/scanner/camera/desktop_camera.dart`). Preview is `Image.memory`; there
  is no camera plugin.
- The shared `camera.dart` system-camera shim and the `capturePhoto` channel
  were deleted. The app must never leave itself for a photo.
- C ABI (desktop): `scanner_camera_available`, `scanner_camera_start`,
  `scanner_camera_stop`, `scanner_camera_running`, `scanner_camera_width`,
  `scanner_camera_height`, `scanner_camera_frame`,
  `scanner_camera_frame_capacity`, `scanner_camera_error`.
  `scanner_camera_frame` returns the byte count, `0` before the first frame,
  `-1` when the buffer is too small and `-2` when no camera was started. Use
  `int32_t`, not `long`, in the ABI (Windows LLP64).
- The grab thread delivers about 12 fps and the shutter takes the newest frame.
  The buffer is allocated at start; if a frame outgrows it, Dart reallocates on
  `-1` using the current capacity. Do not assume the first capacity is final.
- `cameraStop()` is idempotent and joins the thread. A static guard stops the
  feed before process teardown.
- Shutter flow: capture -> `ScannerEngine.read` -> **confirmation card**
  (`scan_confirm.dart`) -> `Insert` / `Review` / `Retake`. Nothing reaches the
  field before `Insert`.
- A reading is "sure" only when `status == 'ok'`, `parseValid != false`,
  confidence `>= 0.55` and the text has no `?`. A weak reading leads with
  `Review`; a failed reading hides `Insert` and offers `Review` only. A correct
  reading can score about 0.665, so do not raise the threshold to the review
  screen's 0.80.
- `Review` pushes the normal `ScanFlowPage`; cancelling it returns to the card,
  and `Retake` inside review keeps the camera open. A matrix reading inserts
  `parts['matrix']`, not the parser text.
- If a build has no `videoio` or no device, the camera page shows a clear
  "camera unavailable" state with a retry; the source sheet still works.

**Build gating and Windows packaging**

- `INFINIT_SCANNER_VIDEO` is set only on desktop when one
  `find_package(OpenCV ... COMPONENTS core imgproc videoio imgcodecs)` call
  succeeds. Never mix an imported `opencv_videoio` target with a fallback
  `OpenCV_LIBS` that lacks it; that links undefined symbols. On failure, fall
  back to `core imgproc` and compile the camera stubs.
- Windows: copy the 64-bit release OpenCV DLLs next to `odecore.dll`
  (`scripts/build_windows.ps1`). Exclude `x86`, debug `*d.dll` and
  `opencv_java*.dll`; they add ~180 MB and nothing loads them. The installer
  and portable zip include the whole bundle.
- The release CI's `choco install opencv` is `continue-on-error`. If it fails,
  the Windows app still builds but has no scanner/camera; check the job's
  "Install OpenCV (optional)" step when a Windows bug is reported.
- Linux bundles ship `libodecore.so` but not OpenCV itself; the target machine
  needs the system `libopencv_{core,imgproc,videoio,imgcodecs}` libraries. This
  is a pre-existing constraint, not a new regression.

**Tests that pin the scanner**

```bash
ctest --test-dir core/build --output-on-failure     # 277 with the recognizer, 276 without
ctest --test-dir scanner/build --output-on-failure  # 3 tests: ink, camera, tokenizer
cd app && flutter analyze && flutter test            # full suite ~792 passed locally (ONNX runtime on loader path)
python3 -m pytest python/tests/test_i18n_guard.py -q # 5 tests
```

- `scanner/tests/test_camera.cpp` pins the closed-feed contract and the
  supported/unsupported split. It never opens a device.
- `app/test/camera_page_test.dart` drives the platform channel and passes
  `useDesktopFeed: false`, because the test host is Linux and would otherwise
  open the real desktop path.
- `app/test/scan_confirm_test.dart` pins insert/review/retake, the weak-reading
  order and the no-reading state.
- `app/test/scan_flow_test.dart` expects the camera source on every platform.
- `app/test/domain_layout_test.dart` pins the domain roots, rejects the
  retired flat folders, resolves every relative import/export/`part`, and
  checks that `models.dart` stays an export barrel.
- Every new `scan.confirm.*` key goes into all 6 locale files. The old
  `scan.camera.system` key was removed with the system-camera fallback.


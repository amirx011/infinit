# Scanner v2 completion audit

Date: 2026-12-09
Spec: `~/infinit-scanner-v2.md`
Code: `main` after the classic-scanner removal in this pass.

This report answers one question: does the shipped code satisfy every
requirement in the proposal? The answer is yes for the reader, the app path and
the deletion of the classical pipeline, with two explicit exceptions: the
decoder still has no `past_key_values` cache, and the published Windows build
does not package the recognizer yet. This file records each requirement
instead of claiming a percentage.

## Requirement by requirement

| Spec | Requirement | Status | Evidence |
|---|---|---|---|
| §1 | Photo goes through decode and a grayscale/RGB model input, no binarization | done | `scanner_read_neural` decodes with `stb_image`, applies EXIF orientation, downscales and resizes/pads to 384×384; `image.cpp` has no thresholding or OpenCV |
| §1 | One engine for photo and ink, strokes rendered to a clean canvas | done | `scanner_read_ink` → `decodeInk` → `renderInkClean` → the same `readImage`; `scanner_read_handwriting` is an ABI alias; Dart `readInk` calls `scanner_read_ink` |
| §1 | Structure from the model: subscripts, nested fractions, matrices, systems, big operators | done | `latexToDocument` produces `matrix`, `system`, `integral`, `sum`, `limit`; 36/36 bundled samples assert kind and expression |
| §1 | No OpenCV needed for image processing | done | `scanner/CMakeLists.txt` finds OpenCV `QUIET` only for the optional desktop camera; Android links none and `ndk_compat.cpp` is deleted |
| §1 | 100% offline, Linux x86_64 and Android arm64 | done | ONNX Runtime and INT8 weights are bundled by the Linux and Android scripts; Android builds the recognizer by default; measured on arm64 in `scanner_v2_android.md` |
| §2 | Delete the 14 classical sources, `glyph_templates.bin` and 8 old tests | done | deleted `preprocess`, `segment`, `glyphs`, `classify`, `structure`, `reader`, `repair`, `trace`, `cloud`, `inkproto`, `cv_bridge.hpp`, `ndk_compat.cpp`, their tests, `scan_debug`, the template bank and its generator |
| §2 | Keep `image`, `camera`; simplify `ink` to `decodeInk` + clean render | done | `ink.{hpp,cpp}` is just decode/render; `image.cpp` is OpenCV-free; `camera.cpp` remains the optional desktop feed |
| §2 | New `tokenizer`, `onnx_engine`, `latex_to_infinit`, new `scanner_api` | done (location differs) | `tokenizer.cpp`, `onnx_engine.cpp` in `scanner/`; the converter is `core/src/latex_doc.cpp`; `scanner_api.cpp` is a neural-only ABI with legacy stubs |
| §3.1 | `scanner/tools/export_model.py` producing `encoder_int8.onnx`, `decoder_int8.onnx`, `vocab.txt`, `model_meta.json` | different implementation | `scanner/tools/mfr_spike/fetch_model.py` and `quantize.py` produce the measured pair named `encoder_model.onnx` and `decoder_model.onnx`; `vocab.txt` and `model_meta.json` exist |
| §3.2 | Deterministic LaTeX to Infinit with `kind` and `parts` | done | `latexToDocument` in core; `test_latex_doc.cpp`; kinds include `expression`, `matrix`, `system`, `integral`, `sum`, `limit` |
| §3.3 | ONNX encoder + beam decoder, cancellation, stage timing | done | `onnx_engine.cpp`, `scanner_read_neural`, `scanner_cancel`, `scanner_stage`; greedy is the default and beam 4 is the review request |
| §3.3 | `past_key_values` decoder for O(T) decoding | not done | the shipped decoder has no KV cache and re-runs the prefix per token; this is the main latency cost in `scanner_v2_android.md`, and it does not change the output |
| §3.4 | Compatible C ABI: load model, unified read, ink read, Top-K alternatives | done | `scanner_model_load(dir, threads)`, `scanner_read` = neural read, `scanner_read_ink`, `top_n` alternatives; session/prototype/debug names remain as safe stubs |
| §3.4 | JSON contract with `status`, `expression`, `latex`, `kind`, `parts`, `alternatives`, timing | done | the result carries the review contract plus `engine:"onnx"` and `timing_ms`; a candidate that cannot be converted is `status:"partial"` with the converter error |
| §3.5 | CMake without a mandatory OpenCV on Android | done | OpenCV is optional and camera-only; the scanner target links `Threads` and, when staged, ONNX Runtime |
| §4 | Load the three model files from assets instead of the template bank | done | `ScannerModelAssets.stage` copies them once per install; `ScannerEngine.load()` passes the directory to `scanner_model_load` |
| §4 | Review sheet: first result, Top-K chips, quick edit | done | `scan_flow.dart` reads greedily, loads beam alternatives in the background under `INFINIT_NEURAL_REVIEW`, and keeps the edit field |
| §4 | Remove per-glyph boxes, Merge/Split and Bar/Script controls | done | `ScanGlyph`, `ScanRelation`, `ScanAlternative`, sessions, overrides, the glyph sheet, the overlay, the calibration page and the prototype store are gone from Dart, l10n and tests |

## Measured evidence

- Accuracy on the committed corpus: 48/48 exact on the C++ INT8 path, 36/36
  end to end through Dart (`reports/scanner_v2_engine.md`).
- Android phone `SM_A175F` (arm64-v8a, Android 17/SDK 37): the installed app
  read all 36 bundled cases exactly through the native engine, at about 0.77 s
  per reading (`reports/scanner_v2_android.md`).
- Converter: 324/324 on the round-trip suite; core 272/272 with ONNX.
- Classical comparison is no longer possible in the shipped tree; the last
  measurement before deletion was 34/36 identical expressions, with the
  recognizer correct on the two disagreements.

## Remaining gaps

1. **KV cache.** The decoder re-runs the token prefix every step. Greedy reads
   are still about 0.8 s on the measured phone, so this is a latency
   optimisation, not a correctness gap.
2. **Windows packaging.** `scripts/windows/build_windows.ps1` stages the win-x64
   runtime and the weights, builds `odecore.dll` with `ODE_SCANNER_ONNX=ON`,
   passes the neural Dart defines and bundles `onnxruntime.dll` when
   `INFINIT_RECOGNIZER=1`. The release workflow still builds Windows without
   that switch; because the classical reader is gone, that build has no scanner
   and the app reports the reader as unavailable. README states this. The path
   was code-reviewed but not run on a Windows runner in this environment.
3. **Arbitrary handwriting.** The 36-case corpus is synthetic and the device
   sweep uses the same cases. The app does not claim 90–100% on arbitrary
   handwritten pages.

## Verdict

The neural reader, the unified ink path, the C ABI, the converter, the review
UI and the removal of the classical scanner are complete and measured. The two
open items are the decoder KV cache (performance) and Windows release
packaging (the Windows release currently ships without a reader). Neither is a
hidden fallback or an unstated accuracy claim.

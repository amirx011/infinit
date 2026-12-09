# Scanner v2 completion audit

Date: 2026-12-09
Spec: `~/infinit-scanner-v2.md`
Code: `main` after `1b81bd9`, plus the Windows and release changes in this pass.

This report answers one question: does the shipped code satisfy every
requirement in the proposal? The short answer is no. The neural reader, the
LaTeX converter, the C ABI and the review UI exist and are measured; the
destructive half of the migration (unifying ink, deleting the classical
pipeline and its tests, dropping the OpenCV requirement) is not done, and it
was deliberately deferred until parity is measured. This file records each
requirement instead of claiming a percentage.

## Requirement by requirement

| Spec | Requirement | Status | Evidence or gap |
|---|---|---|---|
| §1 | Photo goes through decode and a grayscale/RGB model input, no binarization | done | `scanner_read_neural` decodes to `GrayImage` and `onnx_engine.cpp` resizes/pads to 384x384; the classical path is untouched |
| §1 | One engine for photo and ink, strokes rendered to a clean canvas | not done | `scanner_read_handwriting` still calls `runInkDocument`, the classical ink pipeline (`scanner/src/scanner_api.cpp:1455`); `readInk` in Dart still loads `glyph_templates.bin` |
| §1 | Structure from the model: subscripts, nested fractions, matrices, systems, big operators | done | `latexToDocument` produces `matrix`, `system`, `integral`, `sum`, `limit`; 36/36 bundled samples assert kind and expression |
| §1 | No OpenCV needed for image processing | not done | `scanner/CMakeLists.txt` still has `find_package(OpenCV REQUIRED)` for Android; `ndk_compat.cpp` and the OpenCV glue are still compiled |
| §1 | 100% offline, Linux x86_64 and Android arm64 | done | ONNX Runtime and INT8 weights are bundled by `build_linux.sh` and both Android scripts; Android builds the recognizer by default; measured on arm64 in `scanner_v2_android.md` |
| §2 | Delete the 14 classical sources, `glyph_templates.bin` and 8 old tests | not done | all files still exist; deletion is blocked by the ink gap and the absent parity measurement |
| §2 | Keep `image`, `camera`; simplify `ink` to `decodeInk` + clean render | partial | `image` and `camera` are intact; `ink.cpp` still contains segmentation, grouping and the prototype vote |
| §2 | New `tokenizer`, `onnx_engine`, `latex_to_infinit`, new `scanner_api` | partial | `tokenizer.cpp` and `onnx_engine.cpp` exist; the converter lives in `core/src/latex_doc.cpp` instead of `scanner/src/latex_to_infinit.cpp`; the new C ABI is additive, not a replacement |
| §3.1 | `scanner/tools/export_model.py` producing `encoder_int8.onnx`, `decoder_int8.onnx`, `vocab.txt`, `model_meta.json` | different implementation | `scanner/tools/mfr_spike/fetch_model.py` and `quantize.py` produce the measured pair named `encoder_model.onnx` and `decoder_model.onnx`; `vocab.txt` and `model_meta.json` exist |
| §3.2 | Deterministic LaTeX to Infinit with `kind` and `parts` | done | `latexToDocument` in core; `test_latex_doc.cpp`; kinds include `expression`, `matrix`, `system`, `integral`, `sum`, `limit` |
| §3.3 | ONNX encoder + beam decoder, cancellation, stage timing | done | `onnx_engine.cpp`, `scanner_read_neural`, `scanner_cancel`; greedy is the default and beam 4 is the review request |
| §3.3 | `past_key_values` decoder for O(T) decoding | not done | the shipped decoder has no KV cache and re-runs the prefix per token; this is the main latency cost in `scanner_v2_android.md` |
| §3.4 | Compatible C ABI: load model, unified read, ink read, Top-K alternatives | partial | `scanner_model_load(dir, threads)` loads from files (Dart stages the assets first); `scanner_read_neural` is additive; `scanner_read` and `scanner_read_ink` still use the classical reader; there is no parser re-ranking score across candidates |
| §3.4 | JSON contract with `status`, `expression`, `latex`, `kind`, `parts`, `alternatives`, timing | done | the neural result reuses the review contract and adds `engine`; a candidate that cannot be converted is `status:"partial"` with the converter error |
| §3.5 | CMake without a mandatory OpenCV on Android | not done | the ONNX runtime is optional, but OpenCV is still required by the scanner target |
| §4 | Load the three model files from assets instead of the template bank | done | `ScannerModelAssets.stage` copies them once per install; `loadNeural` passes the directory to `scanner_model_load` |
| §4 | Review sheet: first result, Top-K chips, quick edit | done | `scan_flow.dart` reads greedily, loads beam alternatives in the background under `INFINIT_NEURAL_REVIEW`, and keeps the edit field |
| §4 | Remove per-glyph boxes, Merge/Split and Bar/Script controls | not done | those controls still exist for the classical session; the neural session simply does not expose the same boxes |

## Measured evidence

- Accuracy on the committed corpus: 48/48 exact on the C++ INT8 path, 36/36
  end to end through Dart (`reports/scanner_v2_engine.md`).
- Classical comparison on the same 36 samples: 34/36 identical expressions.
- Android: 0.5-1.0 s per reading on a mid-range phone, 36.4 MB APK growth,
  54.9 MB arm64 split (`reports/scanner_v2_android.md`).
- Converter: 324/324 on the round-trip suite; core 271/271 classical and
  272/272 ONNX.

## Open items and what was done in this pass

1. **On-device app-path latency.** Still not measured. There is no phone
   attached, and every local x86_64 emulator attempt crashes qemu with
   SIGSEGV (`-gpu swiftshader_indirect`, `-gpu off`, with and without
   `-accel off`). An x86_64 emulator would not answer the arm64 question
   anyway. The numbers in the Android report remain standalone-bench numbers.
2. **Windows recognizer packaging.** Closed in code:
   `scripts/build_windows.ps1` now fetches the win-x64 runtime and the INT8
   weights, builds `odecore.dll` with `ODE_SCANNER_ONNX=ON`, passes the neural
   Dart defines and bundles `onnxruntime.dll`. The release workflow still
   builds Windows classical, so a failed Windows runtime download cannot break
   a release. Not built on Windows in this environment.
3. **Release CI flip.** Closed for Android: the per-ABI job now sets
   `INFINIT_RECOGNIZER=1` and `INFINIT_NEURAL_REVIEW=1`, and the universal APK
   step carries the same switches.  Android builds default to the recognizer,
   and APK size is not capped.  Linux and
   Windows release jobs are unchanged.
4. **Classical deletion and ink unification.** Not done, on purpose. The
   proposal's ink claim has no measured handwriting corpus here, and the
   recorded decision is to delete the classical internals only after parity is
   measured. Deleting the old tests now would also contradict the project rule
   that tests are never removed to make a change pass; the deviation has to be
   explicit and reviewed, not silent.

## Verdict

The recognizer architecture and its app path are complete and measured on the
committed corpus. The migration that removes the classical pipeline is not
complete: ink still uses it, the old sources and tests are still present, and
the model runtime is not yet the only image dependency. So the answer to
"are all the requirements of the md complete?" is **no**. The missing work is
listed above, with the two honest blockers: no device for the packaged app
timing, and no measured handwriting parity to justify deleting the old path.

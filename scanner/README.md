# Infinit Math Scanner

Photo of a printed formula or strokes from the in-app board → Infinit expression plus named workbench fields.
The module is one on-device neural reader compiled into `libodecore.so`. It needs no Flutter, font or external image library and runs fully offline: `stb_image` decodes the page and ONNX Runtime executes the INT8 encoder and decoder. The old classical template pipeline is gone; only the neural reader remains.

## Capabilities

- Decode PNG, JPEG, BMP, TGA and GIF with `stb_image`, apply JPEG EXIF orientation and area-average downscale to 384×384 grayscale (no binarisation); the bundled `STBI_ONLY_*` set is deliberately small.
- INT8 ONNX vision encoder plus greedy LaTeX decoder (max length 192); `top_n > 1` adds beam alternatives for the review sheet.
- Deterministic LaTeX → Infinit conversion for `kind` and `parts` in `core/src/foundation/presentation/latex_doc.cpp`, covering fractions, roots, powers, sums, integrals, limits, systems and matrices.
- Handwriting board: `decodeInk` + `renderInkClean` feed the same recognizer.
- Cancellation and per-stage timing (`scanner_cancel`, `scanner_stage`).
- Photo, gallery, Android camera, board, crop and review UI.
- Packaging: Android and Linux include the reader; Windows is opt-in with `INFINIT_RECOGNIZER=1`. A Windows build without it ships no reader and its entry points report the reader unavailable.

Measured on the committed corpus:

- 36/36 bundled PNG/photo pairs read exactly end to end through Dart (`app/test/scanner_neural_read_test.dart`).
- 48/48 on the C++ INT8 path, 324/324 on the LaTeX round-trip suite.
- Android arm64 phone: 36/36 exact through the installed app, ≈0.77 s per reading.

This small synthetic corpus is not a claim of 90–100% on arbitrary handwritten pages. Every reading is confirmed by the user and can be edited, replaced from an alternative, or retyped.

## App integration

The scanner shares `libodecore.so` with the rest of the app. Exported C entries:

```c
/* Reader: each returns a malloc'd JSON string released with scanner_free. */
char* scanner_read(const unsigned char* data, size_t size); char* scanner_read_neural(const unsigned char* data, size_t size, int top_n);
char* scanner_read_ink(const unsigned char* data, size_t size); char* scanner_read_handwriting(const unsigned char* data, size_t size);
void scanner_free(char* text);
/* Lifecycle: stage 0 idle, 1 preparing, 3 recognizing, 6 done; version "infinit-scanner 0.3.0". */
int scanner_model_load(const char* dir, int threads); char* scanner_model_info(void);
void scanner_cancel(void); int scanner_stage(void); const char* scanner_version(void);
```

Android's in-app camera lives in the app (Camera2 over the `ir.infinit/camera`
channel), not in the scanner C ABI; desktop builds have no in-app camera.

Legacy session, template-bank, prototype, override, debug-stage and merge/split symbols remain exported as ABI stubs returning `0`, an empty JSON error or `"unavailable"`; the app no longer calls them. `scanner_read_handwriting` is a legacy alias for `scanner_read` (image bytes), not the ink entry point.

`scanner_model_load` points the reader at a directory holding `encoder_model.onnx`, `decoder_model.onnx` and `vocab.txt`; the app stages the bundled weights into its private directory first. `threads = 0` means the platform default: 2 on Android, 4 on desktop. `top_n = 1` is the measured greedy default; above 1 runs a beam and returns extra readings in `alternatives`. `scanner_model_info` reports `built without ONNX Runtime` when the build has no engine. `scanner_cancel` sets an atomic flag that the next read clears; `scanner_stage` is atomic so the UI can name the running stage and cancel between stages.

## Output contract

```json
{
  "ok": true, "status": "ok", "engine": "onnx", "kind": "sum", "parse_valid": true,
  "expression": "sum(1/(n^2), n=1, inf)",
  "latex": "\\sum_{n=1}^{\\infty} \\frac{1}{n^{2}}",
  "parts": {"term": "1/(n^2)", "index": "n", "start": "1", "end": "inf"},
  "confidence": 0.83, "width": 384, "height": 192,
  "lines": ["sum(1/(n^2), n=1, inf)"],
  "timing_ms": {"preprocess": 12.0, "encode": 410.0, "decode": 340.0},
  "warnings": [], "alternatives": []
}
```

`kind` is `expression`, `sum`, `integral`, `limit`, `system` or `matrix`. A matrix reading carries `parts.matrix` in the core's field syntax (`1, 2; 3, 4`) plus `parts.rows` and `parts.columns`. `status` is `ok`, `partial`, `failed` or `cancelled`; `partial` means text and LaTeX were produced but the core parser rejected them (`parse_valid` is false). Errors return `ok: false` with `status` and `error`. Alternatives carry converted `expression`, `latex`, `cost`, `valid`, `kind`, `parts` and `error`. `timing_ms` includes preprocess, encode and decode (legacy stage keys are zeroed); the app also accepts an optional `lineDetails` list.

## Ink input

`scanner_read_ink` takes little-endian bytes: `u32 width`, `u32 height`, `u32 strokeCount`, then per stroke `u32 pointCount` followed by `float32 x/y` pairs. Limits are 4096×4096 pixels, 600 strokes and 4096 points per stroke; malformed buffers and zero dimensions are rejected. `renderInkClean` stamps soft dark discs on a white page, adds margins and hands the image to the recognizer, so photo and ink share one model. Empty input reports `empty writing area`; a stroke document with no writeable strokes reports `the writing area is empty`.

## Flutter side

`app/lib/src/features/scanner/engine/scanner_engine.dart` stages the three model files once in `load()` and runs each read in a background isolate. Reads are serialised because the native engine keeps a single ONNX session. `app/lib/src/features/scanner/flow/` holds the shared flow: source sheet, four-corner crop, review screen and alternatives; the Android camera, handwriting board, capture and matrix helpers live beside it under `app/lib/src/features/scanner/`. Any expression field can open it, and every matrix field in the curriculum renders a rows × columns grid.

## Build and test

```sh
cd scanner
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DONNXRUNTIME_ROOT=third_party/onnxruntime
cmake --build build -j4
cd build && ctest --output-on-failure
# From the repository root:
scripts/common/fetch_onnxruntime.sh      # Linux x86_64 runtime
scripts/common/fetch_scanner_model.sh    # verified INT8 pair + vocab, ~31 MB
scripts/common/run_tests.sh              # native, oracle, audits and Flutter
```

The tests are `scanner_ink`, `scanner_image`, `scanner_api` and `scanner_tokenizer` (the tokenizer test exists only with ONNX Runtime); `mfr_engine` is the standalone ONNX CLI used to benchmark a page.

## Model files

`data/model_v2/` holds the staged pair and metadata; the weights are fetched, never committed: `encoder_model.onnx` (ViT-style vision encoder, 384×384 grayscale input), `decoder_model.onnx` (greedy/beam LaTeX decoder, max length 192), `vocab.txt` (tokenizer vocabulary) and `model_meta.json` (input size, special ids, thread defaults).

`scripts/common/fetch_scanner_model.sh` verifies the SHA-256 of the encoder, decoder and vocab. `tools/mfr_spike/` contains the export and quantisation scripts used to build the pair.

## Samples and tools

```sh
python3 tools/make_plain_samples.py   # printed samples
python3 tools/make_samples.py         # layout samples (needs matplotlib)
python3 tools/run_corpus.py           # measured corpus gate
```

`corpus/` holds 50 typed solver cases and 50 rendered formulas, each as a clean and a photo-like page. `scripts/common/run_corpus.sh` rebuilds the pages, runs the typed half through the exact solver and the rendered half through the shipped INT8 reader, then solves whatever text came back. The report is written to `reports/scanner_corpus.md` (git-ignored). On the maintainer's machine it records 50/50 typed answers, 49/50 clean readings and 50/50 photo readings; the one clean miss is `x/2` read as `X/2`, left in the report rather than hidden.

## Image decoding

The scanner has no OpenCV or video dependency. Image decode, EXIF orientation and resizing are hand-written over `stb_image`. Android uses Camera2 in the app and never links a native camera library; desktop builds have no in-app camera.

## Design rules

- One reader for photos and ink; no second pipeline, no silent fallback.
- Greedy decoding by default; beam only for the explicit "other readings" request, after the first result is on screen.
- The native stage flag is atomic, so the UI can name the stage that is actually running and cancel between stages.
- A reading always carries its LaTeX and timing; a failed parse is visible instead of hidden.

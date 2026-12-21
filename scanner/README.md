# Infinit Math Scanner

Photo of a printed formula or strokes from the in-app board → Infinit
expression plus named workbench fields.

The module is one on-device neural reader. It is compiled into
`libodecore.so`, needs no Flutter, font or image library at runtime, and runs
fully offline: `stb_image` decodes the page and ONNX Runtime executes the INT8
encoder and decoder. The old classical template pipeline is gone; its plan and
measurements stay in `docs/scanner/classical-plan.md` for history only.

## Status

| Stage | State |
|---|---|
| Decode (PNG/JPEG/BMP/WebP/TIFF/GIF), EXIF orientation, area-average downscale | done |
| 384×384 model input, grayscale, no binarisation | done |
| INT8 ONNX vision encoder + greedy LaTeX decoder | done |
| Optional beam for whole-expression alternatives (`top_n > 1`) | done |
| Deterministic LaTeX → Infinit text, `kind`, `parts` (in `core/src/foundation/presentation/latex_doc.cpp`) | done |
| Structure: fractions, roots, powers, sums, integrals, limits, systems, matrices | done |
| Handwriting board: `decodeInk` + `renderInkClean` → same recognizer | done |
| Cancellation and per-stage timing (`scanner_cancel`, `scanner_stage`) | done |
| Photo, gallery, board, crop and review UI | done |
| Android, Linux and Windows packaging | Android/Linux done; Windows opt-in |

Measured on the committed corpus:

- 36/36 bundled PNG/photo pairs read exactly end to end through Dart
  (`app/test/scanner_neural_read_test.dart`).
- 48/48 on the C++ INT8 path, 324/324 on the LaTeX round-trip suite
  (`reports/scanner_v2_engine.md`).
- Android arm64 phone: 36/36 exact through the installed app, ≈0.77 s per
  reading (`reports/scanner_v2_android.md`).

The model is not claimed to reach 90–100% on arbitrary handwritten pages.
Every reading is confirmed by the user and can be edited, replaced from an
alternative, or retyped.

## App integration

The scanner is part of the same `libodecore.so` the rest of the app uses. The
exported C entry points are:

```c
/* Reader. Every call returns a malloc'd JSON string; the caller frees it. */
char*    scanner_read(const unsigned char* data, size_t size);
char*    scanner_read_neural(const unsigned char* data, size_t size, int top_n);
char*    scanner_read_ink(const unsigned char* data, size_t size);
char*    scanner_read_handwriting(const unsigned char* data, size_t size);
void     scanner_free(char* text);

/* Recognizer lifecycle. */
int      scanner_model_load(const char* dir, int threads);
char*    scanner_model_info(void);                     /* caller frees */
void     scanner_cancel(void);
int      scanner_stage(void);
const char* scanner_version(void);

/* Desktop camera feed (OpenCV only when ODE_SCANNER_VIDEO is built). */
int      scanner_camera_available(void);
int      scanner_camera_start(int max_long_side);
void     scanner_camera_stop(void);
int      scanner_camera_running(void);
int      scanner_camera_width(void);
int      scanner_camera_height(void);
long     scanner_camera_copy_frame(unsigned char* out, size_t capacity);
size_t   scanner_camera_frame_capacity(void);
const char* scanner_camera_error(void);
```

The session, template-bank, prototype, override, debug-stage and merge/split
symbols are still exported as ABI stubs. They return `0`, an empty JSON error
or "unavailable" so an old caller cannot crash; the app no longer calls them.

`scanner_model_load` points the reader at a directory holding
`encoder_model.onnx`, `decoder_model.onnx` and `vocab.txt`; the app stages the
bundled weights into its private directory first. `threads = 0` means the
platform default: 2 on Android, 4 on desktop. `top_n = 1` is the measured
greedy default; above 1 runs a beam and returns the extra readings in
`alternatives`. `scanner_model_info` reports
`built without ONNX Runtime` when the build has no engine.

## Output contract

```json
{
  "ok": true,
  "status": "ok",
  "engine": "onnx",
  "expression": "sum(1/(n^2), n=1, inf)",
  "latex": "\\sum_{n=1}^{\\infty} \\frac{1}{n^{2}}",
  "kind": "sum",
  "parts": {"term": "1/(n^2)", "index": "n", "start": "1", "end": "inf"},
  "confidence": 0.83,
  "width": 384,
  "height": 192,
  "lines": ["sum(1/(n^2), n=1, inf)"],
  "timing_ms": {"preprocess": 12.0, "encode": 410.0, "decode": 340.0},
  "warnings": [],
  "alternatives": [],
  "lineDetails": []
}
```

`kind` is `expression`, `sum`, `integral`, `limit`, `system` or `matrix`. A
matrix reading carries `parts.matrix` in the core's field syntax
(`1, 2; 3, 4`), plus `parts.rows` and `parts.columns`. `status` is `ok`,
`partial`, `failed` or `cancelled`; `partial` means text was produced but the
core parser rejected it, so the LaTeX is still shown.

## Ink input

`scanner_read_ink` takes a little-endian buffer: `u32 width`, `u32 height`,
`u32 strokeCount`, then per stroke `u32 pointCount` followed by `float32 x/y`
pairs. `renderInkClean` stamps soft dark discs on a white page, adds margins
and hands that image to the recognizer, so photo and ink share one model.
`scanner_read_handwriting` is the old name for the same operation and is kept
for ABI compatibility.

## Flutter side

`app/lib/src/features/scanner/engine/scanner_engine.dart` stages the three model files once in
`load()` and runs each read in a background isolate. Reads are serialised
because the native engine keeps a single ONNX session.
`app/lib/src/features/scanner/flow/` holds the shared flow: source sheet,
four-corner crop, review screen and alternatives; the camera, handwriting
board, capture and matrix helpers live beside it under
`app/lib/src/features/scanner/`. Any expression field can open it, and
every matrix field in the curriculum renders a rows × columns grid.

## Build and test

```sh
cd scanner
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DONNXRUNTIME_ROOT=third_party/onnxruntime
cmake --build build -j4
cd build && ctest --output-on-failure
```

The tests are `scanner_ink`, `scanner_camera` and `scanner_tokenizer`;
`mfr_engine` is the standalone CLI used to benchmark a page.

From the repository root:

```sh
scripts/common/fetch_onnxruntime.sh      # Linux x86_64 runtime
scripts/common/fetch_scanner_model.sh    # verified INT8 pair + vocab, ~31 MB
scripts/common/run_tests.sh              # native, oracle, audits and Flutter
```

## Model files

`data/model_v2/` holds the shipped pair and its metadata. The weights are
fetched, never committed:

| File | Purpose |
|---|---|
| `encoder_model.onnx` | ViT-style vision encoder, 384×384 grayscale input |
| `decoder_model.onnx` | greedy/beam LaTeX decoder, max length 192 |
| `vocab.txt` | tokenizer vocabulary |
| `model_meta.json` | input size, special ids, thread defaults |

`scripts/common/fetch_scanner_model.sh` verifies the SHA-256 of all three files.
`tools/mfr_spike/` contains the export and quantisation scripts used to build
this pair.

## Samples and tools

```sh
python3 tools/make_plain_samples.py   # printed samples
python3 tools/make_samples.py         # layout samples (needs matplotlib)
python3 tools/make_dataset.py         # training/evaluation dataset
python3 tools/metrics.py              # corpus metrics
```

### Measured corpus

`corpus/` holds 50 typed solver cases and 50 rendered formulas, each as a
clean and a photo-like page. `scripts/common/run_corpus.sh` rebuilds the pages, runs
the typed half through the exact solver and the rendered half through the
shipped INT8 reader, then solves whatever text came back. The committed
report is `reports/scanner_corpus.md`. On the maintainer's machine it records
50/50 typed answers, 49/50 clean readings and 50/50 photo readings; the one
clean miss is `x/2` read as `X/2`, left in the report rather than hidden.

## OpenCV's role

OpenCV is no longer a scanner dependency. The only optional consumer is the
desktop camera preview (`camera.cpp`, `ODE_SCANNER_VIDEO`): `videoio` and
`imgcodecs` are found with `find_package(... QUIET)` and the camera entry
points become stubs when it is absent. Android uses Camera2 in the app and
never links OpenCV. Image decode, EXIF orientation and resizing are
hand-written over `stb_image`.

## Design rules

- One reader for photos and ink; no second pipeline, no silent fallback.
- Greedy decoding by default; beam only for the explicit "other readings"
  request, after the first result is on screen.
- The native stage flag is atomic, so the UI can name the stage that is
  actually running and cancel between stages.
- A reading always carries its LaTeX and timing; a failed parse is visible
  instead of hidden.

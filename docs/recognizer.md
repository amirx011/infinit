# Formula recognizer (`libmathrecog`)

The recognizer turns handwriting — ink strokes from the whiteboard, or a cropped
photo — into LaTeX, and then into the project's expression syntax through the
core's own converter. It is a separate shared library from `libodecore`, so the
ODE engine never depends on ONNX Runtime.

| | |
|---|---|
| Library | `libmathrecog.so` / `mathrecog.dll` |
| Header | `recognizer/include/mathrecog.h` |
| Source | `recognizer/src/` |
| Model | `pix2text-mfr`, int8, 31 MB (`reports/model_selection.md`) |
| Runtime | ONNX Runtime 1.32, CPU only |

## Building

```sh
scripts/build_core.sh               # libodecore (the LaTeX converter lives there)
scripts/fetch_onnxruntime.sh        # ONNX Runtime headers + library (desktop)
scripts/fetch_onnxruntime_android.sh # ONNX Runtime per-ABI libraries (Maven AAR)
scripts/build_recognizer.sh         # libmathrecog + tests
```

`scripts/fetch_onnxruntime.sh` downloads the official ONNX Runtime release for
the platform and falls back to the source mirror plus the PyPI wheel. On
Windows the GitHub assets are not reachable from every network, so
`scripts/build_windows.ps1` takes `onnxruntime.dll` from the official CPython
wheel and builds a one-symbol import library with `lib.exe` (D-050). Android
uses the Maven AAR and stages `libonnxruntime.so` per ABI (D-051). The headers
and the libraries land in `recognizer/third_party/onnxruntime/`, which is not
committed.

CMake variables: `ONNXRUNTIME_ROOT`, `ODECORE_LIBRARY`, `MATHRECOG_TESTS`.

## C API

Every function returns a newly allocated UTF-8 JSON string that the caller must
release with `recog_free()`. No exception escapes: bad input produces
`{"ok":false,...}`.

```c
const char* recog_version(void);                     // "1.0.0"
char* recog_recognize(const char* request_json);     // ink strokes
char* recog_recognize_image(const char* request_json); // photo / pixel buffer
char* recog_list_families(void);                     // model families
void  recog_free(char* text);
```

### `recog_recognize`

```json
{"strokes": [[[x, y, t], ...], ...], "top_n": 3, "max_tokens": 96,
 "module": "ode", "model_dir": "/optional/path"}
```

- `strokes` — one array per stroke, each point `[x, y]` or `[x, y, t]`.
  Coordinates must be finite and within ±1e6. Strokes with fewer than two
  points are ignored; if nothing is left the call returns `empty_input`.
- `top_n` — 1 to 5 candidates (default 3).
- `max_tokens` — decoder budget (default 96).
- `module` — accepted and ignored today; the converter does not need it. It is
  kept so the request shape stays stable when module-specific rules arrive.
- `model_dir` — optional override; otherwise `MATHRECOG_MODEL_DIR`, then the
  usual install locations (see `findModelDir()`).

Response:

```json
{"ok": true,
 "candidates": [{"latex": "\\frac{x}{2}", "expr": "(x)/(2)",
                 "score": 0.91, "parses": true}],
 "timing_ms": 412.5,
 "timing": {"render_ms": 3.1, "preprocess_ms": 9.4,
            "encode_ms": 120.2, "decode_ms": 279.8}}
```

`score` is the geometric mean token probability, in (0, 1]. `expr` is the
LaTeX converted by `ode_solve({"mode":"latex"})`; `parses` says whether the core
parser accepts that expression. A candidate with `parses:false` is still
returned — the UI shows it as "needs editing" instead of hiding it.

**Candidate 0 is always a batch-of-one greedy decode**, because that is the
configuration the measured accuracy in `reports/BELOW_TARGET.md` refers to. The
remaining candidates come from a beam search of width `top_n` run in the same
encoder pass. A batched decoder run can differ from a single-row run in the last
bit; with an int8 model that is enough to flip a token, so the two are decoded
separately.

### `recog_recognize_image`

```json
{"image": "/tmp/crop.png", "top_n": 3}
{"pixels": {"width": 640, "height": 320, "channels": 3, "base64": "..."}}
```

PNG, JPEG and BMP are accepted by path. The pixel buffer is RGB or RGBA bytes in
base64, row-major, top-down. The same response shape as `recog_recognize`.

The photo path does not detect formulas inside a full page: the app crops first.

## Pipeline

1. **Render** (`render.cpp`) — deterministic distance-field rasteriser: every
   pixel's coverage comes from its distance to the nearest stroke segment, so
   round caps and joins fall out of the field. Output is grayscale, 0 = ink,
   255 = paper, 128 px tall, aspect kept, width capped at 1024, 12 px margin,
   3 px stroke. Byte-identical to `mathrecog_research/src/render_df.py`.
2. **Preprocess** (`preprocess.cpp`) — cubic (Catmull-Rom, a = −0.5) resampling
   to 384×384 with half-pixel centres and edge clamping, four taps accumulated
   left to right in float64, then `(v/255 − 0.5)/0.5` and NCHW with three
   channels. Identical to `mathrecog_research/src/preprocess_ref.py`.
3. **Encode** — `pixel_values [1,3,384,384]` → `last_hidden_state [1,578,384]`.
4. **Decode** — `input_ids` + `encoder_hidden_states` → `logits [B,L,1200]`.
   Start token `</s>` (id 2), which is also the end token; `pad` 0. Tokens 0,
   1, 3 and 4 are masked out of the search.
5. **Detokenize** (`tokenizer.cpp`) — byte-level BPE: each vocabulary entry is
   the GPT-2 byte alphabet, inverted back to bytes, then UTF-8. Special tokens
   are dropped. `vocab.txt` is `<id>\t<token>` per line.
6. **Convert** — `ode_solve({"mode":"latex"})` in `libodecore`, then
   `{"mode":"parse"}` to report `parses`.

## Flutter integration

`app/lib/src/recognizer_engine.dart` opens the library once and runs every call
in a background isolate, so the UI thread never blocks and no native pointer
crosses an isolate boundary. `app/lib/src/recognizer/adapt.dart` maps the JSON
candidates onto the `ScanResult` the scan screens already render: candidate 0 is
the reading, the rest are the alternative chips, and a reading the core cannot
parse is shown as `partial` for editing instead of being hidden.

Library search order on the device: `INFINIT_RECOG_LIB`, then the bundled
`lib/libmathrecog.so` (or `mathrecog.dll`), then the build tree. The whiteboard
sends strokes directly; the photo path crops first and sends a PNG. Recognition
is bounded by a 30 s timeout so a stalled model cannot leave a spinner forever.

`ScanRouter` (`app/lib/src/recognition/scan_router.dart`) picks the reader for
each request. The template scanner answers when it returns a parsed reading with
confidence ≥ 0.55; otherwise the neural model runs and wins only when it parses
and is at least as confident. With no package installed the router is a thin
pass-through to the template scanner.

`ModelStore` (`app/lib/src/recognition/model_store.dart`) owns the packages.
The bundled int8 files are extracted from the Flutter asset bundle into the
per-user data directory on first use; other packages are downloaded once,
checked against a pinned SHA-256 and unpacked under `installed/`. `models.json`
records what is installed and which package is active. Settings → Models is the
UI for install, activate, remove, speed test and folder import.

## Model directory

A model folder contains `encoder_model.onnx`, `decoder_model.onnx` and
`vocab.txt`. `vocab.txt` is generated from the tokenizer once:

```sh
python3 - <<'PY'
from tokenizers import Tokenizer
tok = Tokenizer.from_file("models/pix2text-mfr-int8/tokenizer.json")
with open("models/pix2text-mfr-int8/vocab.txt", "w", encoding="utf-8") as f:
    for token, i in sorted(tok.get_vocab().items(), key=lambda kv: kv[1]):
        f.write(f"{i}\t{token}\n")
PY
```

Search order: `model_dir` in the request (the app always sends the active
package), `MATHRECOG_MODEL_DIR`, `<lib dir>/models/pix2text-mfr-int8`,
`<lib dir>/../models/...`, `<lib dir>/../share/infinit/models/...`, then
`models/pix2text-mfr-int8` under the current directory.

## Tests

`recognizer/tests/test_recognizer.cpp` runs under `ctest`:

- 11 hostile requests (null, empty, truncated JSON, NaN, 1e308 coordinates,
  one-point strokes, invalid base64) must each return the documented error code.
- 20 golden samples from `mathrecog_research/src/export_golden.py`: the rendered
  image must match the stored PNG byte for byte, the greedy token ids and LaTeX
  must match the Python harness exactly, candidate 0 must equal the greedy
  result, every candidate must have a probability score, and the image entry
  point must agree with the stroke entry point.

Golden vectors are PNGs plus JSON (`recognizer/tests/golden/`), not raw tensors:
the tensors are 35 MB and reproducible from the strokes.

Without a model the decoding checks print `SKIP` and the rendering checks still
run. `MATHRECOG_REQUIRE_MODEL=1` turns a missing model into a failure, which is
what `scripts/run_tests.sh` sets.

## Licences

ONNX Runtime is MIT. The model is `breezedeus/pix2text-mfr`, also MIT
(Copyright (c) 2022 BreezeDeus); the upstream licence text ships beside the
weights as `app/assets/models/pix2text-mfr-int8/LICENSE`, and the bundling
decision and its measured limits are D-049 and
`mathrecog_research/reports/BELOW_TARGET.md`. The research copies of the model
stay out of the repository; only the 31 MB int8 package is shipped.

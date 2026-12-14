# Scanner v2 — the C++ recognizer path

The Python spike (`scanner_v2_spike.md`) answered whether the model can read our
samples. This report answers the next question: does the C++ path that ships in
the app produce the same readings, and does the deterministic converter emit
exactly what the existing workbenches take?

## What was added

| File | Role |
|---|---|
| `scanner/src/tokenizer.{hpp,cpp}` | Byte-level detokenizer for `vocab.txt` (id → UTF-8), total on malformed ids. |
| `scanner/src/onnx_engine.{hpp,cpp}` | ONNX Runtime encoder/decoder, cubic 384×384 preprocessing, greedy and beam decoding, cancellation. |
| `scanner/tools/mfr_engine.cpp` | Runs the engine on image files outside the app. |
| `core/src/latex_doc.{hpp,cpp}` | LaTeX document → project syntax, `kind` and `parts`. |
| `core/src/latex_conv.cpp` | Added the compact `bare` spelling beside the existing strict `expr`. |
| `scanner/data/model_v2/vocab.txt` | 1 200-entry vocabulary (10 897 bytes, committed). |
| `scanner/data/model_v2/model_meta.json` | Image size, special ids and the measured thread counts (committed). |

The weights (`encoder_model.onnx`, `decoder_model.onnx`, 31.1 MB together with
INT8) stay out of git.  `scripts/common/fetch_scanner_model.sh` downloads them from
the `scanner-model-v2-int8` release asset and verifies each SHA-256; if that
asset is unreachable it falls back to `scanner/tools/mfr_spike/fetch_model.py`
plus `quantize.py`, which needs a Python with `onnxruntime`.

## Parity with the Python spike

The engine was run over the same 48 rows as `mfr_all_greedy.json` (26 dataset
images plus 22 committed samples), 4 threads, greedy, INT8:

- Visually normalised LaTeX agrees with Python on **47/48**. The one difference
  is `plain_frac_like.png`: Python read the minus as `\cdot`, the C++ path read
  it as `-`. Against the sample's ground truth the C++ path is therefore
  **48/48**, not a regression.
- The remaining raw-string differences are layout only: a dropped outer brace
  in `0010`, and `x \, + \, 1` versus `x + 1`. Normalisation treats both as the
  same reading.
- Mean preprocess + encode + decode over the 48 images: **107.5 ms** on the
  development host at 4 threads. The earlier Python median was 115 ms at 20
  tokens; this set includes longer documents, so the comparison is directional,
  not a benchmark.

## Exactness of the converted text

The C++ outputs were converted with `latexToDocument` and compared with the 26
expected strings in `scanner/tests/test_pipeline.cpp`:

- **48/48** candidates convert to a kind and fields the core accepts.
- **0** differences on the 26 pipeline samples, including:
  - `sum(1/(n^2), n=1, inf)` with `term=1/(n^2)`, `index=n`, `start=1`, `end=inf`
  - `lim(sin(x)/x, x->0)` with `expression=sin(x)/x`, `variable=x`, `point=0`
  - `integral(x^2, x, 0, 1)` with `integrand/x/0/1`
  - `[[1,2],[3,4]]` with `rows=2`, `columns=2`, `matrix=1, 2; 3, 4`
  - `2x+y=5,x-y=1` with `equation1` and `equation2`
  - `(dy)/(dx)=3x^2-2x`, not `dy/dx=...`

The compact spelling is produced from the same AST as the strict converter, not
by rewriting its output. `LatexConv::expr` is unchanged, so every existing
strict-converter test still passes; `LatexConv::bare` is the classical form and
is what document/structured readings use.

A conversion that cannot be expressed faithfully fails the reading: the C ABI
returns `status:"partial"`, the raw LaTeX, and the converter's error, instead of
a look-alike expression.  The review screen keeps the empty editor (Use stays
disabled), says why, and offers the raw LaTeX on the clipboard; it never puts
the converter's error or a look-alike into the expression field.

## C ABI

Three additive entry points; the classical reader is untouched:

```c
int   scanner_model_load(const char* dir, int threads);  // 1 = ready
char* scanner_model_info(void);                          // {loaded, dir, error}
char* scanner_read_neural(const uint8_t* data, size_t size, int top_n);
```

`scanner_read_neural` returns the same keys as `scanner_read` (`expression`,
`latex`, `kind`, `parts`, `lines`, `status`, `confidence`, `alternatives`,
`timing_ms`) plus `engine:"onnx"`. It returns `session:0` because the neural
reader has no per-glyph correction session.

A beam explores branches that decode to the same expression, often with
different spacing. Alternatives are deduplicated by converted `kind` and
`expression`, not by raw LaTeX, and each valid one carries its `kind` and
`parts`, so picking it in the review sheet keeps the structure that the
workbench needs. An alternative the converter cannot express stays `valid:false`
and has an empty expression; the sheet shows its raw LaTeX but disables it.

## Build selection

ONNX Runtime is optional in both builds:

```
cmake -S core -B build -DONNXRUNTIME_ROOT=/path/to/ort   # headers + lib
```

`ONNXRUNTIME_ROOT/include/onnxruntime_cxx_api.h` and
`ONNXRUNTIME_ROOT/lib/libonnxruntime.so` are enough. Without them the core
builds exactly as before (271 tests) and the neural entries report
`built without ONNX Runtime`; with them the same build compiles the engine and
runs 272 tests, including the tokenizer test.

Threads: 2 on Android and 4 on desktop, the measured optima from
`scanner_v2_android.md`. Greedy is the default; `top_n > 1` runs a beam for the
review alternatives only.

## Flutter integration

The recognizer is additive in the app too:

- `scripts/common/stage_scanner_model.sh` copies `vocab.txt` and the two INT8 graphs
  into `app/assets/scanner/model_v2/` when `INFINIT_RECOGNIZER=1`, and removes
  stale weights otherwise. Missing weights fail the build when the switch is on.
- `ScannerModelAssets` stages the bundled files once per install into the app's
  private directory (Android `filesDir` through the settings channel, XDG data
  on desktop) and `ScannerEngine.loadNeural` calls `scanner_model_load`.  It
  compares lengths so a current copy is not rewritten on every launch, and it
  evicts rootBundle's cached bytes afterwards; otherwise the 31 MB pair would
  stay in the Dart heap for the life of the process.
- `INFINIT_NEURAL_SCANNER=true` routes `read()` through `scanner_read_neural`;
  any failure falls back to the template reader, so a photo is never lost.
- `INFINIT_NEURAL_REVIEW=true` runs the beam (`top_n=4`) for the review sheet
  as a second request, after the greedy reading is already on screen, and
  merges only its `alternatives`.  Greedy stays the reading; a retake, edit or
  pick replaces the result, so the late alternatives are discarded rather than
  applied to a different image.
- The sheet shows the engine label from `engine`, maps an alternative's
  `kind`/`parts` onto the result and uses `parts["matrix"]` for a matrix, and
  keeps the session-owning result alive when an alternative replaces the view.

Android packages `libonnxruntime.so` beside `libodecore.so` per ABI and turns on
`useLegacyPackaging`, matching the measured 36.4 MB growth. ONNX Runtime and
the weights remain outside git; `scripts/fetch_onnxruntime*.sh`,
`scripts/common/fetch_scanner_model.sh` and the quantize step recreate them.

The Linux bundle copies `libonnxruntime.so.1` beside `libodecore.so` and links
the SONAME with relative symlinks.  Following `ldd` alone would miss it: the
host has no search path for the runtime, only the build's `$ORIGIN` rpath, so
the dependency looked resolved-to-nothing and the bundle shipped without it.
A full `INFINIT_RECOGNIZER=1 ./scripts/linux/build_linux.sh` build was checked: the
bundle contains the INT8 pair and `vocab.txt` under `data/flutter_assets`, and
`ldd lib/libodecore.so.0` resolves `libonnxruntime.so.1` from the bundle.
`scripts/common/fetch_onnxruntime.sh` now reuses an already staged runtime instead of
re-downloading 34 MB.

`app/test/scanner_neural_read_test.dart` exercises the path the app uses --
Dart, `scanner_model_load`, ONNX Runtime, the converter, `ScanResult` -- with
the checkout weights staged into a temporary directory.  It skips when the
native core reports `built without ONNX Runtime` (the classical CI build) and
runs locally against a build made with `INFINIT_RECOGNIZER=1`:

```sh
INFINIT_LIB=<build>/lib/libodecore.so LD_LIBRARY_PATH=<ort>/lib \
  flutter test test/scanner_neural_read_test.dart
```

## Bundled corpus through the app path

A separate case stages the weights through the real `rootBundle` (not a
checkout bundle) and compares every staged length with the source file, which
pins the `assets/scanner/model_v2/` declaration that decides whether a release
APK can find the model at all.  It skips unless the weights are staged with
`INFINIT_RECOGNIZER=1`.

The same test reads all 36 `scanner/samples` images (18 renders and their
photo variants) with INT8 and greedy decoding.  All 36 return `status:"ok"`,
convert to a document, and keep the expected expression: integral, limit, sum,
system, matrix, derivative, the fraction/root/power/log/trig families, and the
plain-text variants.  The type is right as well -- `integral`, `limit`, `sum`,
`system`, `matrix`, `expression` -- so the review screen's parts and the
workbench fields receive the right shape for every sample.

Running the classical reader (`scanner_read` through `libodecore`) on the same
36 images gives the same expression on 34; the two differences are `mixed.png`
and `mixed_photo.png`, where the template reader returns `hx)` and
`6x)=x*(2-1)/(x+2)` and the recognizer returns `fx=...`.  On this corpus the
recognizer is therefore not worse, and the only shared caveat is the `f(x)`
spelling below.  The corpus is synthetic (rendered TeX and its photo
variants), so this is not parity on arbitrary camera photos; the classical
reader remains the default.

One limitation is visible in that sweep: `f(x)` becomes `fx` in the compact
form, because the expression converter reads an unknown name followed by a
group as an implicit product (`f*x`), and a parenthesis around a single symbol
is transparent.  The core parser splits short letter runs, so `fx` parses back
as `f*x`; the reading is consistent, but a user who meant function application
sees a product.  Known functions (`sin`, `ln`, `sqrt`, ...) are unaffected, and
the compact converter has never claimed unknown-function application.

## Still open

- The first on-device app run with the packaged model should re-measure load,
  greedy and beam latency; the numbers in `scanner_v2_android.md` come from the
  standalone bench.  No phone was attached to this machine, so only the APK
  sizes in that report were measured after packaging.  The local x86_64
  emulators crash during startup (qemu SIGSEGV), so they could not stand in.
- Packaging exists for Android, Linux and Windows.  `scripts/windows/build_windows.ps1`
  stages the win-x64 runtime and the weights, passes `INFINIT_NEURAL_SCANNER`
  and bundles `onnxruntime.dll` when `INFINIT_RECOGNIZER=1`; the release
  workflow still builds Windows classical, so that path has not been run on a
  Windows runner yet.  Both the Android universal APK and the per-ABI splits
  now build with the recognizer; APK size is not capped.
- The recognizer is the default Android build (`INFINIT_RECOGNIZER=0` opts out).
  A universal APK carries one runtime per ABI and is correspondingly larger;
  that is accepted rather than treated as a budget violation.

## Update, 2026-12-09: the classical reader is gone

The sections above describe the migration while both readers coexisted. The
classical pipeline has now been deleted, so the following statements have
changed:

- `scanner_read` is the neural read. `scanner_read_ink` renders the strokes and
  calls the same model. `scanner_read_handwriting` is an alias. There is no
  template fallback; a build without ONNX Runtime returns
  `built without ONNX Runtime` and the app shows the reader as unavailable.
- `scanner/CMakeLists.txt` builds only `image`, `stb_impl`, `ink`, `camera` and
  `scanner_api`, plus `tokenizer`/`onnx_engine` when the runtime is staged.
  OpenCV is optional and camera-only.
- The session, prototype, override, debug-stage and merge/split entry points
  remain as ABI stubs returning `0`, an empty error or "unavailable", so an old
  caller cannot crash. Dart no longer calls them.
- `app/test/scanner_neural_read_test.dart` is the app-path corpus test;
  `scanner_engine_test.dart` pins the FFI surface and skips the model tests when
  the native build has no runtime. The old classical tests were deleted with
  the code they covered, by explicit decision after the 36/36 device sweep.

Windows is the one platform where the release workflow still builds without
`INFINIT_RECOGNIZER=1`; that build now has no reader at all, which README and
`scanner_v2_completion.md` state as an open item.

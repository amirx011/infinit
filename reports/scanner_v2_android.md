# Scanner v2 — Android and performance pass

Date: 2026-12-09
Model: `breezedeus/pix2text-mfr`, ONNX, INT8 dynamic quantization
Harness: `scanner/tools/mfr_spike/` (`quantize.py`, `android_bench.cpp`)

This pass answers the two questions the proposal left open: does INT8 hold the
accuracy, and does the engine fit an Android split APK and a real time budget.
Numbers below were produced on this desktop unless marked otherwise.

## Accuracy and latency, fp32 vs INT8

Same 48 committed cases, greedy decoding, 4 intra-op threads:

| Weights | Exact | CER | Median | Mean |
|---|---|---|---|---|
| fp32 (117.6 MB) | 47/48 | 0.21 % | 246 ms | — |
| INT8 (31.1 MB) | 48/48 | 0 % | 115–137 ms | 141 ms |

INT8 is both smaller and better here: the single fp32 miss (`-` read as
`\cdot` on `plain_frac_like.png`) disappears. This is one 48-image set, not a
generalisation claim, but it means quantization is not a quality trade-off we
have to argue about.

Thread scaling on the same set (INT8, median per reading, 20 tokens median):

| Threads | Median | ms per token |
|---|---|---|
| 1 | 283 ms | 14.2 |
| 2 | 154 ms | 7.7 |
| 4 | 115 ms | 5.8 |

The decoder is the cost: every token re-runs the whole prefix on
`decoder_model.onnx`, which has no `past_key_values`. Encoder alone is one pass.

## Size

APK size is not capped. These are the measured parts:

| Component | Size |
|---|---|
| INT8 model pair (`encoder_model.onnx` + `decoder_model.onnx`) | 31.1 MB |
| fp32 pair (for reference) | 117.6 MB |
| `onnxruntime-android` 1.32.0, arm64 `libonnxruntime.so` | 36.3 MB |
| `onnxruntime-mobile` 1.18.0, arm64 `libonnxruntime.so` | 3.7 MB |

So:

- full ORT with uncompressed native libraries: 31.1 + 36.3 ≈ **67 MB** on top
  of the classical arm64 split;
- full ORT with compressed native libraries: ≈ **36 MB** growth;
- mobile ORT: 31.1 + 3.7 ≈ **35 MB**, but it cannot load the graph.

`onnxruntime-mobile` stops at 1.18.0 (no 1.32 release), so the cheaper runtime is
also an older one. The graph only needs opset 11 and standard quantized ops
(`DynamicQuantizeLinear`, `MatMulInteger`, `ConvInteger`, `Erf`); whether the
mobile package carries those kernels is a device test, not something to assume.
If it does not, the remaining option is a trimmed ORT built from source, which
this sandbox cannot fetch.

## Device measurement (Samsung SM-A175F, MediaTek MT6789, 8 cores, Android 17)

Full `onnxruntime-android` 1.32, INT8 weights, CPU provider, greedy decoding,
two runs per case after one warm-up:

| Case | Tokens | Encode | Decode | Total |
|---|---|---|---|---|
| `0000` (linear) | 9 | 360 ms | 134 ms | 494 ms |
| `integral` | 19 | 382 ms | 301 ms | 683 ms |
| `0008` (trig) | 22 | 368 ms | 340 ms | 708 ms |
| `0003` (nested fraction) | 23 | 439 ms | 441 ms | 880 ms |
| `matrix` | 38 | 367 ms | 639 ms | 1 006 ms |

Threads matter less than on desktop and the sweet spot is 2, not 4: this SoC is
2×Cortex-A76 + 6×A55, and 4 or 6 intra-op threads are slower than 2 (e.g.
`0003` 791 ms at 4 threads but 1 281 ms at 6). One thread costs about 1.7× on
the encoder (663 ms) but the decoder degrades less.

Model load from the pushed files is 250 ms (encoder) + 220 ms (decoder) once,
so the engine must stay resident after the first scan — it cannot be built per
recognition.

All five readings decoded to the same LaTeX the desktop produced, so INT8 on
arm64 is numerically sound on this device.

`XNNPACK` crashes this quantized graph, and this build exposes no `NNAPI`
provider at all (its provider list is DML/QNN/OpenVINO/SNPE/XNNPACK/WebNN/
WebGPU/CoreML/MIGraphX), so there is no accelerator path to try.

## `onnxruntime-mobile` is a dead end for this model

The 3.7 MB mobile runtime rejects the graph twice over:

1. plain `.onnx` input: "ONNX format model is not supported in this build" — it
   only loads ORT-format models, so the weight pair has to be converted with
   `convert_onnx_models_to_ort`;
2. after conversion: missing `ConvInteger` (quantized convolution), then, with
   `MatMul`-only quantization, missing `Where`.

`Where` is not an artefact of quantization: it is in the original fp32 encoder
(`/embeddings/Where_0`, `/embeddings/Where_1`, from the ViT position-embedding
interpolation branch). The mobile package's op set simply does not include it,
so the only ways past it are a model re-export without that branch (we do not
have the PyTorch weights) or a custom ORT build with that op added.

## Size measurements

| Packing | Growth on the arm64 split |
|---|---|
| model + full ORT, native libs uncompressed (AGP default) | ≈ 67 MB → the split lands near 105 MB |
| model + full ORT, native libs compressed (`extractNativeLibs`) | ≈ 36 MB (31.1 MB model is 22.5 MB gzipped, 36.3 MB lib is 13.7 MB gzipped) |
| model + mobile ORT | ≈ 35 MB, but the runtime cannot load the model |

So the realistic options are full ORT with compressed native libraries, or a
trimmed custom ORT build (needs the source, which this sandbox cannot fetch).

## What blocked the device number

- No phone is attached (`adb devices` empty).
- Both local x86_64 AVDs (`infinit30`, `infinit_test`) crash the emulator
  process with SIGSEGV right after the guest connects to adb, on two different
  graphics settings. That is this sandbox's qemu, not the app.
- An x86_64 emulator would not answer the arm64 question anyway.

The arm64 benchmark is built and waiting:

```sh
NDK=~/Android/Sdk/ndk/29.0.14206865
$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android26-clang++ \
  -std=c++17 -O2 -I <ort-headers> scanner/tools/mfr_spike/android_bench.cpp \
  -o mfr_bench -L <ort>/jni/arm64-v8a -lonnxruntime
adb push mfr_bench libonnxruntime.so encoder_model.onnx decoder_model.onnx 0000.rgb /data/local/tmp/mfr/
adb shell 'cd /data/local/tmp/mfr && LD_LIBRARY_PATH=. ./mfr_bench encoder_model.onnx decoder_model.onnx 0000.rgb 4 3'
```

It prints per-stage milliseconds and the token ids, so the ids can be decoded
with the real tokenizer to confirm the reading is still correct on device.

## Decisions taken from this pass

1. Ship INT8, greedy, 2 threads on Android (4 on desktop).
2. `onnxruntime-mobile` cannot run this graph; drop it unless a model re-export
   without the position-embedding `Where` ever appears.
3. Full `onnxruntime-android` with compressed native libraries is the shipped
   choice (~36 MB growth); uncompressed would grow the split by ~67 MB, which is
   also fine if a build chooses it.
4. One reading costs 0.5–1.0 s on a mid-range phone, so the UI needs a progress
   state and `scanner_cancel()` from the first day the engine is wired in.
5. Keep the classical pipeline until the LaTeX→Infinit converter exists.  The
   recognizer later became the Android default build (D-098).

## Wired into the app

`INFINIT_RECOGNIZER=1` now fetches the Android AAR, stages
`libonnxruntime.so` beside `libodecore.so` for each ABI, copies the INT8 model
into Flutter assets (downloaded from the verified model release, never git) and
passes `INFINIT_NEURAL_SCANNER=true` to Dart.
`useLegacyPackaging` is on, matching the compressed 36 MB row above.

Two packaging traps here fail silently and are now closed:

- Gradle's native task did not declare `INFINIT_RECOGNIZER` or the weights as
  inputs.  Turning the recognizer on after a classical build therefore skipped
  the task and reused a classical `libodecore.so` with a neural Dart snapshot.
- Flutter's bundle task only tracks the assets named in its depfile.  The
  weights land inside an asset directory that `pubspec.yaml` already declares,
  so without declaring them as inputs the bundle was reused and the APK
  shipped ONNX Runtime with no model.

Both tasks now take the switch and the model files as inputs, and the bundle
also depends on the native task, so staging always happens first.

## Measured size of the packaged app (arm64-v8a)

Both APKs come from the same tree and command; only `INFINIT_RECOGNIZER` and
the Dart defines differ.

| Build | APK | Contents |
|---|---|---|
| classical | 18.5 MB (18,461,544 B) | `libodecore.so` only |
| recognizer | 54.9 MB (54,871,086 B) | + `libonnxruntime.so`, INT8 pair, vocab |

That is 36.4 MB growth, matching the compressed estimate: weights 22.6 MB
gzipped and runtime 13.7 MB gzipped.  The classical APK contains neither
`libonnxruntime.so` nor any model file, and its `libodecore.so` has no
`DT_NEEDED` entry for the runtime.

The per-ABI release build (`INFINIT_RECOGNIZER=1
./scripts/android/build_android_apks.sh`) was checked end to end:

| Split | APK | `libonnxruntime.so` |
|---|---|---|
| arm64-v8a | 52.7 MB (52,666,914 B) | 36.3 MB |
| armeabi-v7a | 50.9 MB (50,906,106 B) | 25.8 MB |
| x86_64 | 55.8 MB (55,771,114 B) | 45.0 MB |

These are the final artifacts, rebuilt after the classical sources and the
glyph bank were deleted; that is about 2 MB smaller per split than the
recognizer build compared above, which still carried the template scanner.

The scan flow shows a progress state while the model runs.  The review sheet
reads greedily first and only then, when `INFINIT_NEURAL_REVIEW=1`, asks for
beam alternatives in the background; the user never waits 3.8x longer for the
reading itself. The next on-device run should
confirm the packaged model still loads with 2 threads and re-check the 0.5–1.0 s
reading; the numbers above came from the standalone bench.

The emulator route is open, but only with the host GPU. `infinit30` reaches
`adb` and then kills qemu with SIGSEGV when it uses SwiftShader or lavapipe; the
crash is in the render thread, not in KVM. `-gpu host` boots the same API 30
image on this machine, and the AVD was set to 1080x2400 at 420 dpi so the phone
layout is exercised. That guest runs the x86_64 split and the whole board path
(a drawn `x`, a typed symbol, undo/redo, clear confirmation, the reading card
and the review sheet). It is still not an arm64 timing device, so the 0.77 s
figure above remains the phone measurement.  The release workflow now builds the per-ABI splits with
`INFINIT_RECOGNIZER=1` and `INFINIT_NEURAL_REVIEW=1`, so the next tagged
release produces the recognizer artifacts without a manual switch.

## Update, 2026-12-09: packaged app measured on a phone

The arm64 phone path is now measured with the installed app, not the standalone
bench. On `SM_A175F` (arm64-v8a, Android 17/SDK 37) the bundled engine read all
36 corpus cases exactly at about 0.77 s per reading. The APKs were installed
from `release/` after signature verification, and the recognizer was the only
reader in the APK. This closes the "next on-device run" note above.

The classical reader has been removed, so the split/universal APKs now contain
one reader only: ONNX Runtime, the INT8 pair and `vocab.txt`. There is no
classical build to compare against or fall back to. The final universal APK
rebuilt from this tree is 106,623,086 B (106.6 MB; 101.7 MiB on disk) and holds
three `libodecore.so`, three `libonnxruntime.so`, the INT8 pair and `vocab.txt`,
with no `glyph_templates.bin`.

The same universal APK was installed and driven through the UI as a smoke
check: the review sheet labelled the read "Read by the neural recognizer",
showed the beam alternatives and a parseable expression. That run used a
screenshot whose right edge was cut mid-character, so it produced a trailing
`(z)` from the crop; it checks the packaged path and the review surface, not
accuracy, which the 36-case sweep above measures.

Windows still builds without the recognizer by default. Because no classical
reader remains, that release has no scanner until the Windows job is flipped to
`INFINIT_RECOGNIZER=1`; see `scanner_v2_completion.md`.

## Update, 2026-12-10: board cleanup and the working emulator route

The handwriting board was reduced to the controls that do something. The dead
"other readings" action and the "fit all" button are gone; the ink path never
asked for top-N alternatives and the board already fits itself on open. "Stylus
only" is gone too, because it silently turned finger drawing off; one finger
draws and two fingers pan, with no hidden mode. The toolbar is now undo, redo,
pen/eraser and an overflow menu with guide lines and a confirmed clear. The
title fits at 393 dp, the reading card is always present (empty, reading,
busy or error) so the symbol row and the buttons no longer jump, a failed read
shows "couldn't read the writing" instead of raw LaTeX, and the 14 symbol keys
wrap instead of being clipped at the edges. Clear asks for confirmation and
cancels the pending recognition and autosave.

The emulator is usable for this work: `-gpu host` with the API 30 AVD set to
1080x2400 at 420 dpi boots and stays up, while SwiftShader and lavapipe crash
in the render thread. On that guest the x86_64 split read a drawn `x`, a typed
`π`, undo/redo, guide lines, clear-confirmation and the review hand-off without
a layout overflow. The final artifacts rebuilt from this tree are the universal
106,623,086 B APK and the arm64 52,666,914 B, armeabi-v7a 50,906,106 B and
x86_64 55,771,114 B splits, all signed with the same `CN=Infinit Lab`
certificate.

A second pass finished the two board gaps left by the first. A draft restored
from an earlier app session now says so in a banner with "Clear" and "Close";
a draft saved moments ago in the same session reopens silently, because a
banner on every reopen would be noise. Typed quick symbols no longer land in a
fixed corner: they join the ink at the right of the last stroke (or at the
centre of the visible board when it is empty), so a tapped `π` appears next to
what the user just wrote; a full row wraps under the expression instead of
stacking on the right edge. The reading strip keeps one height for empty,
busy, error and simple readings and scrolls a long typeset expression
sideways instead of overflowing. The control panel below the canvas is capped
at 45% of the page height and scrolls within that cap, so the board still has
room on a 320 dp phone at 200% text (checked in every shipped language) instead
of overflowing the page. The same pass fixed two neighbours of that layout: the
resume notice moves its action under the message at large text, and the
scan-source sheet scrolls instead of clipping its last option. The app-bar
title is clamped to 1.3x so it stays readable rather than collapsing to a bare
ellipsis. On the API 30 guest shrunk to 840x1491 px (320 dp at 420 dpi) with
the in-app text size at 200%, the board, the resume notice, the clear
confirmation, the canvas and the symbol palette all rendered without a layout
overflow, and the scan-source sheet scrolled to its handwriting and type
options; the same pass ran in all six shipped languages as a widget test. Verified on the same API 30 guest in Persian: the
resume banner after a reinstall, a typed `π` beside the drawn ink, the
confirmed clear, and the reading strip at 1080x2400.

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

## Size budget

The proposal approved 40–60 MB of growth. The model is fine; the runtime is the
problem:

| Component | Size |
|---|---|
| INT8 model pair (`encoder_model.onnx` + `decoder_model.onnx`) | 31.1 MB |
| fp32 pair (for reference) | 117.6 MB |
| `onnxruntime-android` 1.32.0, arm64 `libonnxruntime.so` | 36.3 MB |
| `onnxruntime-mobile` 1.18.0, arm64 `libonnxruntime.so` | 3.7 MB |

So:

- full ORT: 31.1 + 36.3 ≈ **67 MB** on top of the current 38 MB arm64 split —
  over the approved budget and over Play's 100 MB APK ceiling for that split;
- mobile ORT: 31.1 + 3.7 ≈ **35 MB** — inside the budget.

`onnxruntime-mobile` stops at 1.18.0 (no 1.32 release), so the cheaper runtime is
also an older one. The graph only needs opset 11 and standard quantized ops
(`DynamicQuantizeLinear`, `MatMulInteger`, `ConvInteger`, `Erf`); whether the
mobile package carries those kernels is a device test, not something to assume.
If it does not, the remaining option is a trimmed ORT built from source, which
this sandbox cannot fetch.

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

1. Ship INT8, greedy, 4 threads as the candidate default.
2. Do not adopt full `onnxruntime-android`; it breaks the size budget.
3. Treat `onnxruntime-mobile` 1.18.0 as the leading candidate and make "does it
   run this INT8 graph" the first device check.
4. Keep the classical pipeline as default until the device run and the
   LaTeX→Infinit converter both exist.

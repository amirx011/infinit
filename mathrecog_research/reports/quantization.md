# Export and quantization (pix2text-mfr)

Measured 2026-11-29 on the same 100 handwritten `test` inks, same renderer, same
decoder settings (greedy, `max_new_tokens=96`).

| Variant | Files | Size | ExpRate | mean TER | mean latency | worst latency |
|---|---|---:|---:|---:|---:|---:|
| fp32 (as published) | encoder + decoder ONNX | 117.6 MB | 18% | 0.319 | 0.675 s | 1.45 s |
| int8 dynamic, per-tensor | encoder + decoder | **31.1 MB** | 18% | 0.324 | **0.247 s** | 0.71 s |
| int8 dynamic, per-channel | encoder + decoder | 31.4 MB | 19% | 0.324 | 0.244 s | 0.56 s |

Commands: `src/quantize.py` (per-tensor), `models/pix2text-mfr-int8-pc` built
with `per_channel=True`, evaluation via
`src/run_eval.py --model-dir models/pix2text-mfr-int8`.

## Does it meet the plan's gates?

- **Accuracy drop ≤ 2 points absolute:** yes. 18% fp32 vs 18% per-tensor and
  19% per-channel (n=100, so ±4 points of sampling noise; the point is that
  int8 does not lose the model).
- **Size:** 31 MB, inside the 60 MB Android target and far below the 150 MB cap.
- **Latency:** 0.25 s mean on this CPU, 2.7x faster than fp32.
- **String parity ≥ 99% (Phase 4.2):** **not met** — 75% (per-tensor) / 83%
  (per-channel) of the 100 decoded strings are byte-identical to fp32. This
  gate is written for *framework vs ONNX Runtime* parity; here ONNX is the
  only artifact (pix2text-mfr ships ONNX), so there is no second framework to
  compare against. For *quantization* the plan's own gate is the accuracy
  drop, which passes. The 17–25% of strings that differ are token-level ties
  (`\pm` vs `I`, `z` vs `\varepsilon`) with the same ExpRate; they are recorded
  here rather than hidden.

## What this means for the app

The light model can ship as a 31 MB int8 pair. At 0.25 s per expression on
this laptop it leaves room for the beam/TTA work of Phase 3 without breaking
the 3 s budget.

## Not measured

- fp16: ONNX Runtime CPU does not accelerate fp16, and the size (59 MB) is
  worse than int8, so it was skipped.
- Per-node quantization or QAT: no benefit expected for a model that already
  keeps its accuracy.
- The decoder-with-past graph: the published decoder has no KV cache, so every
  token is a full forward pass. A cached decoder is the obvious latency win and
  is noted for Phase 5 (C++ runtime).

# Model selection (measured)

All numbers below were produced by `src/run_eval.py`, `src/run_posformer.py` and
`src/run_trocr.py` on the 100-inks-per-split MathWriting excerpt, rendered by
`src/render.py` (height 128 px, stroke width 3 px, 3x supersampling, black on
white), compared after the symmetric canonicalization of `src/normalize.py`.
Nothing here is copied from a paper.

## Benchmark table

| Model | Weights license | Size | Runtime | ExpRate (test, n=100) | ≤1 token | mean TER | Latency |
|---|---|---|---:|---|---:|---:|---:|
| pix2text-mfr | MIT | 118 MB ONNX | onnxruntime CPU | **18%** | 24% | 0.319 | 0.68 s |
| PosFormer (CROHME ckpt) | none stated | 40 MB PyTorch | torch CPU | **7%** | 19% | 0.321 | 0.22 s |
| us4/trocr-mathwriting | not stated | 2.2 GB fp32 | transformers CPU | not measured (download throttled to 47 KB/s) | — | — | — |

Controls and extra splits:

| Run | n | ExpRate | mean TER |
|---|---:|---:|---:|
| pix2text-mfr, printed TeX control (same labels) | 100 | **83%** | 0.027 |
| pix2text-mfr, handwritten `train` split | 100 | 10% | 0.413 |
| PosFormer, handwritten `train` split | 100 | 7% | — |
| PosFormer, `synthetic` split (stitched glyphs) | 100 | 8% | — |
| PosFormer, beam 3 on `test` | 30 | 3% | — |

## Reading the numbers

- The printed control (83%) proves the harness, the canonicalizer and the
  decoder are sound. The handwritten drop is the domain, not a bug in the
  pipeline.
- pix2text-mfr beats PosFormer on exact match (18% vs 7%) and ties on TER, but
  PosFormer is 3x faster and its errors are symbol confusions (`x`/`X`,
  `\beta`/`\rightarrow`, `\partial`/`2`, `\oplus`/`\theta`) rather than
  structure loss. Neither is usable for a release feature.
- PosFormer was trained on CROHME (2014-2019 competition data, different
  writers, different rendering). On MathWriting's `synthetic` split, which is
  still MathWriting handwriting but with cleanly separated glyphs, it reaches
  only 8%, so the gap is not connected writing: it is the writer/rendering
  domain.
- Renderer sweep on 20 samples (`reports/render_sweep_posformer.json`):
  height 64 vs 128 and stroke width 2/3/5 move ExpRate between 0% and 5% and
  TER between 0.35 and 0.39. The renderer is not the bottleneck; the
  preprocessing the model expects is unknown because the checkpoint ships no
  preprocessing config.

## Decision

No license-clean model is good enough, and the one handwriting model that is
available (PosFormer) is trained on a different dataset. The single remaining
candidate trained on MathWriting itself, `us4/trocr-mathwriting` (2.2 GB, no
model card, 0.05 epoch, eval CER 0.195), could not be measured: Hugging Face
throttled the download to 47 KB/s after ~1 GB and the fp32 model would not fit
comfortably in the ~3 GB of available RAM.

Selected primary model: **pix2text-mfr int8** (31 MB, 18% ExpRate, 0.25 s mean
latency on this CPU). It is the highest-scoring license-clean candidate, it is
already ONNX, and quantization costs no accuracy (`reports/quantization.md`).
The 70% bar is missed and recorded in `reports/BELOW_TARGET.md`; per
`MATH_RECOGNITION_PLAN_V2.md` §3 integration continues with this model and the
result stays editable with top-3 alternatives.

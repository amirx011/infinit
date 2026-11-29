# Progress

## 2026-11-29 — Step 0c: model selection closed, quantization measured

Owner decision (2026-11-28): licenses are not a constraint during research
(D-007); nothing is committed or shipped.

Done:

- PosFormer (CROHME) wired into the same harness: 7% ExpRate on `test`, 8% on
  `synthetic`, 3x faster than pix2text. Renderer sweep (height 64/128, width
  2/3/5) moves ExpRate between 0% and 5%, so preprocessing is not the issue.
- `us4/trocr-mathwriting` (the only MathWriting-trained checkpoint, 2.2 GB)
  could not be downloaded: Hugging Face throttled to 47 KB/s after ~1 GB.
  Recorded as unmeasured, with the reason, in `reports/BELOW_TARGET.md`.
- Dynamic int8 quantization of pix2text-mfr: 117.6 MB -> 31.1 MB, ExpRate 18%
  (unchanged), latency 0.675 s -> 0.247 s. Per-channel: 19%, 0.244 s.
  `reports/quantization.md`.
- `reports/BELOW_TARGET.md` written: the 70% bar is missed (18% measured), with
  error categories and four options for the owner.
- Selected primary model: pix2text-mfr int8, 31 MB.

Next (Phase 5 of the recognition plan): C++ recognizer module with ONNX Runtime,
golden tests against the Python renderer, then the Flutter whiteboard and the
LaTeX→Infinit converter. The editable result and top-3 alternatives are
mandatory at this accuracy.

Open issues:

- 70% bar missed (BELOW_TARGET.md). Needs the owner: fine-tune budget or a
  narrower scope.
- `us4/trocr-mathwriting` unmeasured (download throttling, 2.2 GB vs 3 GB RAM).
- The published decoder has no KV cache; a cached decoder graph is the main
  latency win left on the table.

## Phase 5 progress (2026-11-29)

- Domain slice built (`src/domain_slice.py`): labels with at least one of
  `\frac \sqrt \int \sum \lim`, a trig/log/exp function, a derivative mark or an
  `=` sign, over `test` + `valid`. 124 of 200 samples, list saved to
  `reports/domain_slice.json`.
- **Domain slice measured: 16.9% ExpRate, 0.375 TER, 0.54 s mean latency**
  (`reports/eval_domain_df_ref.jsonl`, n=124). This is the number the owner's
  70% bar refers to; it is 53 points short.
- C++ recognizer written and tested: `recognizer/` with `libmathrecog.so`,
  renderer, preprocessing, tokenizer, greedy + beam decoding, C ABI.
- Golden test: 20/20 rendered images byte-identical to Python, 20/20 greedy
  token ids and LaTeX identical, 200 checks pass.
- `docs/recognizer.md` documents the API and the pipeline.

## Boost measurement (2026-11-29)

- `src/boost_eval.py`: beam search, parser rescoring through `libodecore`, TTA.
- Domain slice, int8: greedy 15.3% (19/124), beam-3 oracle 20.2% (25/124),
  parser rescoring 16.1% (20/124). TTA rejected (D-013).
- Corrected an earlier reporting error: the 16.9% domain number was the fp32
  model, not the shipping int8 one. `BELOW_TARGET.md` now separates them.

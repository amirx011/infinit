# Progress

## 2026-11-28 — Step 0b: handwriting-trained model (in progress)

Owner decision: licenses are not a constraint during research (D-007). Nothing
is committed or shipped.

- PosFormer (CROHME checkpoint, 40 MB) vendored under `vendor/` and wired into
  the same renderer/eval harness (`src/run_posformer.py`).
- Environment for it: torch 2.15.0+cpu, torchvision 0.29.2, einops,
  torchmetrics; `pytorch_lightning` replaced by a two-line shim because only
  `LightningModule` is needed and no trainer is used.
- Blocked while the 40 MB checkpoint finishes downloading (the server resets
  HTTP/2 streams around 20 MB; resuming with HTTP/1.1).

## 2026-11-28 — Step 0: recognition feasibility spike (done)

Done:

- Environment measured and recorded (`reports/env.md`).
- Host repo checked: `main`, clean, HEAD `0887109`.
- License table built with fetched evidence (`reports/licenses.md`).
- MathWriting excerpt downloaded and parsed (100 inks per split).
- Deterministic renderer, InkML reader, LaTeX canonicalizer, eval harness and
  printed-TeX control written under `src/`.
- pix2text-mfr (MIT, ONNX) benchmarked end to end:
  - handwritten `test`: **18% ExpRate**, 24% within one token, TER 0.32;
  - handwritten `train`: **10%**, TER 0.41;
  - printed TeX control, same labels: **83%**, TER 0.027;
  - latency 0.68 s mean, 1.45 s worst case on this CPU.
- Findings written (`reports/spike_findings.md`), owner decisions listed
  (`reports/BLOCKERS.md`).

Conclusion: the runtime side is feasible (118 MB, 0.68 s, CPU-only), but no
permissively licensed handwriting model exists among the candidates. The
feature cannot reach the 70% bar without an owner decision on B-001/B-002.

Next (blocked on the owner):

- Pick one of the four options in `reports/spike_findings.md`.
- If "narrow the scope" is chosen, the next step is a constrained
  symbol-recognition prototype with the existing math keypad as the fallback.
- If a model is accepted, continue with Phase 0/1 of
  `MATH_RECOGNITION_PLAN_V2.md` and re-run this harness on the full test split
  (≥ 500 samples).

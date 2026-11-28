# Step 0 — Recognition feasibility spike: findings

Date: 2026-11-28. Everything below is measured on this machine
(`reports/env.md`); nothing is estimated.

## The question

Can offline handwriting recognition be built on the host app with a
permissively licensed pretrained model, at the plan's minimum bar of
**≥ 70% ExpRate on a handwritten domain slice**?

## The short answer

**No, not with the models that are license-clean today.** The best
permissively licensed model that runs offline reaches **18%** on handwritten
expressions, while the same model reads the same formulas printed at **83%**.
The 65-point gap is the handwriting domain itself, not the harness.

## Measurements

`pix2text-mfr` (MIT, ONNX, 118 MB, TrOCR architecture), greedy decoding,
`max_new_tokens = 96`, CPU only:

| Input | n | ExpRate | ≤ 1 token error | mean TER | mean latency |
|---|---:|---:|---:|---:|---:|
| Handwritten inks, `test` split | 100 | **18%** | 24% | 0.32 | 0.68 s |
| Handwritten inks, `train` split | 100 | **10%** | 19% | 0.41 | 0.68 s |
| **Printed control**: same labels, real TeX render | 100 | **83%** | 90% | 0.027 | — |

The printed control uses `latex` + `dvipng` on the exact ground-truth labels and
the same decoder, so it isolates the input domain: the pipeline, the
canonicalizer and the decoder are sound.

Per-structure accuracy on the handwritten `test` split:

| Subset | n | ExpRate |
|---|---:|---:|
| contains `=` | 50 | 22% |
| contains `^` | 45 | 22% |
| contains `_` (subscript) | 57 | 9% |
| contains `\frac` | 17 | 24% |
| contains `\sqrt` | 5 | 20% |
| contains `\partial` / `\nabla` | 6 | 33% |
| label ≤ 20 chars | 38 | 29% |
| label > 40 chars | 17 | 12% |

Subscripts are the weakest structure (9%); short expressions are roughly three
times more likely to be read exactly than long ones.

## Why the clean models are all printed-only

| Model | Weights license | Trained on | Status |
|---|---|---|---|
| pix2text-mfr | MIT | printed formulas | measured, 18% |
| PP-FormulaNet_plus-S/M/L | Apache-2.0 | printed formulas | not measured, printed |
| UniMERNet tiny/small | Apache-2.0 | printed formulas | not measured, printed |
| pix2tex / LaTeX-OCR | MIT | printed formulas | not measured, printed |
| PosFormer | **no LICENSE in the repo** | CROHME (handwriting) | blocked |
| Texo | AGPL-3.0 | printed | blocked |
| texify | GPL-3.0 | printed | blocked |
| CROHME-trained weights in general | — | CROHME, research terms | blocked |
| MathWriting-trained weights | — | MathWriting, **CC-BY-NC-SA** | NC taint |

Full evidence in `reports/licenses.md`. The pattern is systematic: the
permissive models are printed-formula recognizers, and every handwriting-trained
model found is GPL/AGPL, unlicensed, or trained on non-commercial research data.

## Runtime constraints are not the problem

- Model size: 118 MB for the measured model (target ≤ 60 MB after quantization,
  hard cap 150 MB) — the encoder+decoder pair already fits the hard cap.
- Latency: 0.68 s mean, 1.45 s worst case on a mid-range laptop CPU — under the
  3 s budget without quantization.
- RAM: runs comfortably in the 2.3 GiB available; no GPU needed.

So the engineering half of the feature is feasible. The blocker is the model.

## Options for the owner

1. **Accept a handwriting-trained model with unclear terms.** PosFormer is
   40 MB and is the cheapest real handwriting model, but its official repo has
   no license and its HF mirror's Apache-2.0 claim is a third-party statement.
   This needs written permission from the authors, or an explicit owner
   decision to accept the risk.
2. **Fine-tune a clean base on handwriting data.** Any public handwriting data
   (MathWriting, CROHME) is non-commercial, so the resulting weights inherit
   that restriction unless the training data is collected in-house. Also needs
   GPU time (cost unknown until one measured step time exists).
3. **Narrow the scope.** Handwriting only for a small symbol set (digits,
   `x`, `y`, `+ - = ^ / ( )`) with a constrained decoder, or drop handwriting
   from v1 and keep the math keypad plus the existing classical scanner, which
   already reads printed math at 28/28 committed samples.
4. **Collect owner samples first** (Phase 7 of the plan): a few hundred
   expressions in the owner's own handwriting, used as the benchmark, and as
   the seed of an in-house dataset that has no license problem.

Recommendation: **3 + 4 now, revisit 1 or 2 with the owner's decision.**
The app already has a working scanner and a math entry path; shipping a
handwriting tab at 18% would hurt users more than its absence.

## What this spike did not verify

- Only 100 inks per split (excerpt), not the ≥ 500 of the full plan.
- Only one model measured; the Paddle/UniMERNet candidates need an export step.
- Greedy decoding only, no n-best, no test-time augmentation, no parser rescoring
  (the plan's Phase 3 boosts, which usually add several points).
- No Android device or emulator; all numbers are desktop CPU.
- No domain slice of the app's own expressions (`y' = y`, integrals): the
  excerpt has 0 integrals and only 5 square roots.
- The canonicalizer is mine (`reports/DECISIONS.md` D-002), not the dataset's
  internal one, so absolute ExpRate may differ by a few points from published
  MathWriting numbers. The printed-vs-handwritten gap does not depend on it.

# License and availability table (spike, 2026-11-28)

The host project is MIT, so a model is usable only if its **weights** are
permissive (Apache-2.0 / MIT / BSD). AGPL, GPL and non-commercial terms are
blockers until the owner accepts them in writing.

| Candidate | Weights license | Code license | Size | ONNX ready | Handwriting-trained | Verdict |
|---|---|---|---|---|---|---|
| **pix2text-mfr** (breezedeus) | MIT | MIT (Pix2Text) | 118 MB (enc 87.5 + dec 30.1) | **yes**, encoder+decoder | no (printed formulas, TrOCR) | **usable** |
| **PP-FormulaNet_plus-S** (PaddlePaddle) | Apache-2.0 | Apache-2.0 (PaddleOCR) | 264 MB (Paddle) | no, needs `paddle2onnx` | no (printed) | **usable after export** |
| **PP-FormulaNet_plus-M** | Apache-2.0 | Apache-2.0 | 624 MB | no | no (printed) | usable on desktop only |
| **UniMERNet tiny / small** (wanderkid) | Apache-2.0 | Apache-2.0 | 432 / 812 MB (.pth) | no, needs export | no (printed) | usable after export |
| **pix2tex / LaTeX-OCR** (lukas-blecher) | MIT (repo) | MIT | ~25 MB | community exports | no (printed) | usable, not measured |
| **Texo** | **AGPL-3.0** | AGPL-3.0 | ~20 MB | yes (community) | no | **blocked** |
| **texify** (VikParuchuri) | **GPL-3.0** | GPL-3.0 | ~300 MB | yes (Xenova) | no (printed) | **blocked** |
| **PosFormer** (SJTU-DeepVisionLab) | **none in repo** (`license: null`), a third-party HF mirror claims Apache-2.0 | none | 40 MB | no | **yes (CROHME)** | **blocked / unclear** |
| **posformer-mathwriting-GGUF** (cstr) | BSD-2 (card) but card says trained on CROHME | — | 38 MB | GGUF only | yes | provenance unclear |
| CROHME-trained models in general | — | — | — | — | yes | research-only data provenance |
| **MathWriting dataset** | **CC-BY-NC-SA 4.0** | Apache-2.0 (code) | 3.1 GB | — | — | evaluation only; **training = NC taint** |

Evidence (fetched during the spike):

- `https://raw.githubusercontent.com/breezedeus/Pix2Text/main/LICENSE` → "MIT License, Copyright (c) 2022 BreezeDeus"
- `https://huggingface.co/breezedeus/pix2text-mfr/raw/main/README.md` → `license: mit`, TrOCR architecture
- `https://raw.githubusercontent.com/PaddlePaddle/PaddleOCR/main/LICENSE` → Apache License 2.0
- `https://huggingface.co/PaddlePaddle/PP-FormulaNet_plus-S/raw/main/README.md` → `license: apache-2.0`, official PaddlePaddle org
- `https://raw.githubusercontent.com/opendatalab/UniMERNet/main/LICENSE` → Apache License 2.0
- `https://api.github.com/repos/VikParuchuri/texify` → `spdx_id: GPL-3.0`
- `https://api.github.com/repos/SJTU-DeepVisionLab/PosFormer` → `license: null` (no LICENSE file in the repo)
- HF tags: `ToniDO/TeXtract_Texo` and `cstr/texo-distill-gguf` → `license:agpl-3.0`
- `https://raw.githubusercontent.com/google-research/google-research/master/mathwriting/README.md` → data "CC BY-NC-SA 4.0"

## Consequence

Every **permissively licensed** candidate is a *printed-formula* recognizer.
Every **handwriting-trained** model found so far is either GPL/AGPL, has no
license, or was trained on CROHME/MathWriting, whose data terms are
non-commercial. This is the central blocker for the handwriting feature and it
needs an owner decision before Phase 2 of `MATH_RECOGNITION_PLAN_V2.md`.

## Own capture (2026-12-10)

The app now writes an opt-in, on-device JSONL corpus of confirmed handwriting
samples (D-102). It is the only in-domain training data with no third-party
terms: the user draws the ink, confirms the expression, and can export or
delete it at any time. It is not uploaded. Fine-tuning on this corpus carries
no NC/AGPL taint and is the intended path for any future handwriting model.

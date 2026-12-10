# Below target: the 70% ExpRate bar is not met

Target (`MATH_RECOGNITION_PLAN_V2.md` §3): **≥ 70% expression exact match on the
handwritten domain slice**, with "correct within top-3" and "≤ 1 token error"
reported alongside.

Measured: **15%** on the domain slice with the shipping int8 model, **7%** with
the handwriting-trained PosFormer. Nothing below is estimated.

The domain slice is defined by tokens (`src/domain_slice.py`): at least one of
`\frac \sqrt \int \sum \lim`, a trig/log/exp function, a derivative mark or an
`=` sign. 124 of the 200 `test`+`valid` inks qualify; the list is fixed in
`reports/domain_slice.json`. **This is the slice the 70% bar refers to, and the
shipping int8 model measures 15.3% (19/124) exact, 20.2% (25/124) correct within
the top-3 candidates and 22.6% (28/124) within top-5** (`reports/boosts.md`).

## Measured numbers (100 inks per split unless stated, this CPU)

| Model | Split / input | ExpRate | ≤ 1 token | mean TER | Latency |
|---|---|---:|---:|---:|---:|
| pix2text-mfr fp32 | handwritten `test` | 18% | 24% | 0.319 | 0.68 s |
| pix2text-mfr int8 (31 MB) | handwritten `test` | 18% | 24% | 0.324 | 0.25 s |
| pix2text-mfr fp32 | **domain slice** (`test`+`valid`, n=124) | 16.9% | 24% | 0.375 | 0.54 s |
| pix2text-mfr int8 | **domain slice**, top-3 | 20.2% | — | 0.314 | 0.76 s |
| pix2text-mfr int8 | **domain slice** (`test`+`valid`, n=124) | **15.3%** | — | 0.314 | 0.76 s |
| pix2text-mfr int8 | `test`, shipping renderer + preprocessing | 16% | 22% | 0.323 | 0.37 s |
| pix2text-mfr int8 per-channel | handwritten `test` | 19% | — | 0.324 | 0.24 s |
| pix2text-mfr fp32 | handwritten `train` | 10% | 19% | 0.413 | 0.68 s |
| pix2text-mfr fp32 | **printed TeX control** | **83%** | 90% | 0.027 | — |
| PosFormer (CROHME) | handwritten `test` | 7% | 19% | 0.321 | 0.22 s |
| PosFormer (CROHME) | handwritten `synthetic` | 8% | — | — | 0.61 s |
| PosFormer (CROHME) | handwritten `train` | 7% | — | — | — |

The printed control isolates the pipeline: the same decoder reads the same
labels at 83% when they are typeset, so the harness, the canonicalizer and the
decoder are sound. The gap is the handwriting domain.

## Main error categories (from `reports/eval_pix2text.jsonl` and `eval_posformer_test_beam1.jsonl`)

1. **Subscripts are the weakest structure**: 2% (PosFormer) and 9% (pix2text)
   exact when the label contains `_`, against 18% overall.
2. **Symbol confusions**, not structure loss: `x`↔`X`, `v`↔`V`, `\beta`↔`\rightarrow`,
   `\partial`→`2`, `\oplus`→`\theta`, `\pm`→`I`, `z`→`\varepsilon`,
   `\sqrt`→`5qr`. Both models keep the layout and lose the glyphs.
3. **Length**: labels ≤ 20 characters 29% exact (pix2text), > 40 characters 12%;
   PosFormer 16% and 0%.
4. **Notation the vocabulary lacks**: `\nabla`, `\oplus`, `\langle`, `\rangle`
   are absent from the CROHME vocabulary, so PosFormer cannot ever produce them.

## Why the numbers are low, in order of evidence

1. Every permissively licensed model was trained on **printed** formulas
   (`reports/licenses.md`). Their accuracy on handwriting is not a tuning
   problem: the printed control is 65 points higher.
2. The only handwriting-trained checkpoint available (PosFormer) was trained on
   **CROHME**, a different collection of writers and renderings. It does not
   transfer: 8% even on MathWriting's `synthetic` split, which has cleanly
   separated glyphs.
3. The one checkpoint trained on MathWriting itself (`us4/trocr-mathwriting`,
   2.2 GB fp32) **could not be measured here**: Hugging Face throttled the
   download to 47 KB/s – 1.4 MB/s, and 1.08 GB of 2.23 GB was reached before
   the attempt was stopped; the model also needs ~2.5 GB of RAM in fp32 with
   only ~3 GB available. It is a 0.05-epoch fine-tune with no model card and
   eval CER 0.195 on its own validation split, so it is not expected to close a
   52-point gap, but this is an expectation, not a measurement.

## Options for the owner

1. **Short CPU/GPU fine-tune of the small model on domain-slice data.**
   The int8 model is 31 MB and the pipeline is ready; what is missing is
   in-domain training data. Public handwriting data (MathWriting, CROHME) is
   non-commercial, so the resulting weights inherit that unless the owner
   accepts it (D-007 already defers this). **Cost is not estimated**: no step
   time has been measured on a GPU, and this machine has none. A rough
   feasibility check on CPU is possible but would take days per epoch for the
   118 MB model.
2. **Narrow the scope.** Handwriting for a small symbol set (digits, `x`, `y`,
   `+ - = ^ / ( )`) with a constrained decoder, or handwriting only for the
   module input that the math keypad already covers. This is the only option
   that can be verified on this machine in this run.
3. **Hybrid input.** Ship the whiteboard with the recognised text **always
   editable**, top-3 alternatives, and the math keypad next to it (the UI/UX
   plan already specifies the editable result and the alternative chips). At
   18% the first candidate is often wrong; at 24% within one token the user can
   usually fix it in a keystroke or two.
4. **Collect the owner's own samples first** (Phase 7): a few hundred
   expressions in the owner's handwriting, used as the benchmark and as the
   seed of an in-house dataset with no license problem.

The plan (§3) says to continue the remaining phases with the best model marked
`BELOW_TARGET` so integration is not blocked. That is what happens next:
pix2text-mfr int8 (31 MB, 0.25 s) is the primary model, PosFormer is not used
(no license, worse accuracy), and every screen that consumes a recognition
result keeps the editable field and the alternatives.

## Update 2026-12-10 — fine-tuning is data-bound, so the corpus is the app's own

Two CPU fine-tunes of the rebuilt fp32 graph (`src/torch_mfr.py`) measured what
200 real MathWriting inks can do, always evaluated on the same 100-ink `test`
slice where the shipped int8 checkpoint scores 18% exact:

| Recipe | Train loss | Test ExpRate |
|---|---|---|
| Full model, 8 epochs, lr 5e-5, batch 2 | 12.8 → 0.41 (memorised) | **4%** (18% before) |
| Decoder only (`--freeze-encoder`), 6 epochs, lr 1e-4 | 17.2 → 0.75 | **6%** (18% before) |

Both collapse: the small set is memorised and the model forgets the domain it
shipped with. A cautious learning rate and a frozen encoder reduce the damage
but do not create accuracy. Hyper-parameters are not the bottleneck; sample
volume on the device's own distribution is.

The app therefore grows its own corpus (D-102 in `reports/DECISIONS.md`):
Settings → Data → "Handwriting samples" is opt-in and off by default. When it
is on, confirming a scan that started on the handwriting board appends one
JSONL row with the strokes, canvas size, typed anchors, the accepted expression
and its LaTeX. Export copies the file and opens the share sheet; Delete removes
it; the file never leaves the device on its own. The native side caps it at
5,000 rows / 32 MB.

`src/corpus.py` rebuilds the board image from the strokes (black 7-px
round-capped lines on white at the stored canvas) and feeds the same
`preprocess_ref` resize, so the trainer sees the device's own rendering:

```bash
.venv/bin/python src/train_mfr.py \
  --corpus ~/Desktop/infinit-handwriting-*.jsonl \
  --eval-corpus heldout.jsonl \
  --freeze-encoder --epochs 6 --batch 2 --lr 1e-4
```

Samples that mixed ink with typed palette glyphs are skipped, because the glyph
font is not reproducible outside Flutter. No accuracy claim is made for this
path until enough confirmed samples exist; the 48 synthetic app images are a
pipeline check, not handwriting evidence.

The export was exercised on a real phone (SM-A175F, Android 15, 1080×2340) with
the release APK.  Two confirmations produced two JSONL rows; both were readable
by `src/corpus.py`, and the rebuilt rasters matched the board at the stored
358×371 canvas.  The run also caught a labelling bug and pinned the fix: an
edited confirmation used to be labelled through `mode:"parse"`, which
canonicalises "2+3" to "5"; the engine now exposes `mode:"format"` and the
exported row is `expression:"2+3"`, `latex:"2 + 3"`, `edited:true`, with the
model's original reading kept as `original_latex`.  These two rows (one of them
deliberately relabelled through adb) are a pipeline check, not a corpus and not
an accuracy result.

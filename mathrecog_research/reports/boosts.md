# Recognition boosts: n-best, parser rescoring, TTA

The measured baseline is 17% expression exact match on the domain slice
(`reports/BELOW_TARGET.md`). This report asks whether decoding and rescoring can
move that number without training anything.

Everything here is measured with `src/boost_eval.py` on the same 124 inks
(`reports/domain_slice.json`), the shipping renderer (`render_df.py`, height 128,
stroke 3) and the shipping preprocessing (`preprocess_ref.py`), with the int8
model. Latency is wall time on this CPU, one process.

## What is measured

- **greedy** — the shipping candidate 0: batch-of-one argmax, budget 96.
- **oracle@k** — a sample counts when *any* of the k candidates matches the
  label exactly. This is the ceiling the alternative chips expose to the user.
- **rerank (keep greedy)** — the app's rule: keep the greedy reading unless the
  project's LaTeX converter rejects it and an alternative converts and parses.
- **rerank (parser first)** — the plan's rule: take the highest-scoring
  candidate the parser accepts, greedy included.
- **TTA vote** — the ink is rendered at stroke widths 2.5, 3.0 and 3.5, the
  candidate lists are merged, and the most frequent reading wins (score breaks
  ties).

The converter calls `libodecore` through its C ABI (`mode:"latex"` then
`mode:"parse"`), so the filter is exactly what the app applies.

## Where the errors are (greedy, domain slice)

| Category | Samples |
|---|---:|
| exact | 21 / 124 |
| wrong symbols, same shape | 90 / 124 |
| reading much longer than the label | 13 / 124 |
| empty | 0 |

The wrong-symbol cases are systematic, not random noise:

- `\nabla` read as `\exists`, `\partial` as `\rho`, `\langle` as `\angle`,
  `\neg` as `-`;
- subscripts read as digits or operators: `I_{x}` → `\pm_{x}`, `A_{\psi}` →
  `A_{4}`, `F_{\neg}` → `F_{7}`;
- a handwritten `c` read as `C` and vice versa.

These are handwriting-domain confusions. A decoder-side boost can recover a
correct reading that is already in the beam, but it cannot invent one the model
never proposes; that is why oracle@k matters more than reranking here.

## Results

Filled from `reports/eval_boost_greedy_beam3_summary.json`,
`reports/eval_boost_beam5_summary.json` and `reports/eval_boost_tta_summary.json`.

| Configuration | ExpRate | oracle@k | rerank (keep greedy) | rerank (parser first) | TTA vote | mean latency |
|---|---:|---:|---:|---:|---:|---:|
| greedy only, fp32 model | 16.9% (21/124) | — | — | — | — | 0.54 s |
| greedy only, int8 model | 15.3% (19/124) | — | — | — | — | 0.76 s |
| greedy + beam 3, int8 | 15.3% (19/124) | 20.2% (25/124) | 16.1% (20/124) | — | — | 0.76 s |
| greedy + beam 3, int8, TTA 2.5/3.0/3.5 | 14.5% (18/124) | 20.2% (25/124) | 15.3% (19/124) | 15.3% (19/124) | 14.5% (18/124) | 5.92 s |
| greedy + beam 5, int8 | 15.3% (19/124) | 22.6% (28/124) | 16.1% (20/124) | 16.1% (20/124) | — | 2.96 s |

## Reading the result

Three findings, all measured:

1. **The alternatives are worth showing.** Beam 3 raises the ceiling from
   15.3% to 20.2%: on 6 more samples the correct reading is in the list even
   though the greedy answer is wrong. Beam 5 reaches 22.6% (+9 samples) but
   costs 2.96 s against 0.76 s, so the shipping default stays at top-3 and the
   wider search is an opt-in. The plan's "correct within top-3" number is
   20.2%.
2. **Parser rescoring recovers one sample** (15.3% → 16.1%). The converter is a
   weak filter: 46.8% of samples have at least one candidate that converts and
   parses, but a wrong reading often parses too (it is still valid LaTeX). It is
   cheap — no extra model pass — so it stays, but it is not the missing 55
   points.
3. **TTA is rejected.** Rendering the same ink at 2.5, 3.0 and 3.5 px and voting
   costs 5.9 s per formula and does not beat beam 3 at all (oracle is identical
   at 20.2%). The first width in the list is also the one whose greedy result is
   reported, and 2.5 px is worse than the shipping 3.0 px. Recorded as D-013;
   `--tta-widths` remains in the script so the experiment can be repeated.

The remaining gap is the handwriting domain: the model does not propose the
right reading for 79.8% of the domain slice, and no decoder-side trick can pick
a candidate that is not in the list. The honest options are the ones in
`BELOW_TARGET.md`: fine-tuning on in-domain ink, a handwriting-trained model, or
accepting a lower bar with the editable result and top-3 alternatives.

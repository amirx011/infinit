# Scanner v2 spike — measured, not assumed

Date: 2026-12-09
Model: `breezedeus/pix2text-mfr` (TrOCR-style vision encoder/decoder, ONNX
weights shipped by the model repo, `license: mit` on the model card)
Harness: `scanner/tools/mfr_spike/` (weights in the user cache, never in git)

The scanner-v2 proposal replaces the classical pipeline with a neural
formula recogniser. Before anything is deleted, the model was run over our own
labelled images with the model's own preprocessing (DeiT processor: squash to
384×384, rescale 1/255, mean/std 0.5) and scored against the same ground truth
the current scanner already passes. "Exact" means equal after folding purely
visual LaTeX variants (see the harness README); a different operator is never
folded.

## Results

| Set | Cases | Exact | CER | Median latency |
|---|---|---|---|---|
| `scanner/dataset` (the `metrics.md` images) | 12 | 12/12 | 0 | — |
| `scanner/samples` (committed renders) | 36 | 35/36 | 0.28 % | — |
| Combined, greedy | 48 | 47/48 | 0.21 % | 246 ms (168–470 ms) |
| Combined, beam 4 | 48 | 47/48 | 0.21 % | 926 ms, mean 4.1 s |

The classical pipeline scores 12/12 on the same dataset and 26/26 on the
sample table in `scanner/tests/test_pipeline.cpp`. So on this set the neural
model is at parity, not better; what it adds is structure the classical reader
only approximates (subscripts, `\lim`, matrices) and what it loses is the
per-glyph boxes.

The single real error is `plain_frac_like.png`: `x + 1 = 2 (x - 3)` read as
`2 \, ( \mathrm{x} \cdot 3 )` — a minus read as `\cdot`. Its blurred twin is
read correctly.

Structural cases were read correctly:

| Kind | Model output (normalised) |
|---|---|
| integral | `\int_{0}^{1} x^{2} \, dx` |
| sum | `\sum_{n=1}^{\infty} \frac{1}{n^{2}}` |
| limit | `\lim_{x \to 0} \frac{\sin x}{x}` |
| system | `2 x + y = 5 , x - y = 1` |
| matrix | `[1&2\\3&4]` via `\left[\begin{array}{ll}…\end{array}\right]` |

## Representation notes for the LaTeX→Infinit converter

The model is consistent about spelling, and the converter has to accept it:

- functions come out letter-spaced: `\operatorname { s i n }`, `\operatorname* { l i m }`;
- upright letters from plain-text renders: `\mathrm { x }`;
- primes as `f ^ { ' }`;
- thin spaces and `\!` inside exponents: `2 ^ { x \, + \, 1 }`;
- matrices as `\left[ \begin{array} { l l } … \end{array} \right]`, with a
  trailing `\\` before `\end{array}`;
- `\frac` and `\sqrt` are always the plain forms (no `\dfrac`).

## Latency

Greedy decoding stays inside the 150–400 ms the proposal claims on this
desktop (4 threads, 168–470 ms). Beam 4 costs 3–4× and has a heavy tail:
weak beams never emit EOS and run to `max_length`, which is what turned an
earlier 8 s median into 0.9 s after adding Hugging Face's early-stop rule.
Beam 4 matched greedy on every case, so the extra 3.8× buys nothing on this
set.
The experiment used `decoder_model.onnx`, which re-runs the whole prefix every
step; the proposed `decoder_model_merged.onnx` (with `past_key_values`) is not
in the model repo, so the O(T) path would have to be exported by us.
Mobile numbers are still unknown — they need a measurement on a device, not an
extrapolation.

## What this does and does not say

- Does: the model reads our committed samples as accurately as the classical
  reader, including integrals, sums, limits, systems and matrices, at
  interactive speed on desktop CPU with greedy decoding.
- Does not: predict accuracy on arbitrary handwritten photos. 48 synthetic
  images over 20 distinct expressions are a gate, not a benchmark, and no
  percentage should be quoted as a product claim.

## Next step (before any deletion)

1. Write `latex_to_infinit` with a test per kind (expression, matrix, system,
   integral, sum, limit) over these exact model outputs; the converter, not the
   model, is where the remaining failure modes live.
2. Wire the ONNX engine behind a flag; keep the classical pipeline and its
   tests as the default until the converter covers every `expect_kind`.
3. Measure on Android (arm64) and pick greedy vs beam from that number.
4. Only then remove `trace.cpp`/`cloud.cpp`/`inkproto.cpp` and the old tests,
   with the removal recorded as an explicit deviation from the
   "never delete tests" rule.

Steps 1–3 are done: the C++ engine and the converter are described in
`scanner_v2_engine.md`. The model reads all 48 rows against ground truth on the
C++ path, the converted text matches the classical pipeline's 26 expected
strings exactly, and the Android choices are in `scanner_v2_android.md`. Step 4
(deletion) is still deliberately not started.

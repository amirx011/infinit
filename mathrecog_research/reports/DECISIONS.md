# Decisions

One entry per non-trivial choice made during the recognition spike.

## D-001 — Use the MathWriting excerpt, not the full 3.1 GB archive
The excerpt archive (1.5 MB) already contains 100 inks for each of `train`,
`valid`, `test`, `synthetic`, `symbols`. At the measured 1.3 MB/s the full
archive costs ~40 minutes and adds no new capability for a feasibility check.
Recorded limitation: 100 samples per split instead of the ≥500 the full plan
requires.

## D-002 — Compare with a symmetric canonical form
Both prediction and label go through `src/normalize.py`:
`\frac{a}{b}` → `(a)/(b)`, `\sqrt{x}` → `sqrt(x)`, `\sqrt[n]{x}` → `root(x,n)`,
`\left/\right` removed, `\dfrac/\tfrac` → `\frac`, `\cdot/\times` → `*`,
`\mathrm/\text/\operatorname` unwrapped, whitespace removed, single-token
braces dropped. Exact string equality on the canonical form is ExpRate.
This is stricter than "mathematically equivalent" and looser than raw string
equality; it is applied identically to both sides, so it cannot favour either.

## D-003 — Renderer parameters
Stroke height 128 px, margin 12 px, stroke width 3 px, 3x supersampling with
Lanczos downscale, black on white, aspect ratio preserved, width capped at
1024 px. Deterministic and dependency-free (PIL only), so the C++ port can
reproduce it bit-for-bit in the golden tests.

## D-004 — First measured candidate: pix2text-mfr
Chosen because it is the only candidate that is simultaneously (a) MIT,
(b) already exported to ONNX with separate encoder/decoder graphs, and
(c) small enough (118 MB) for the 2.3 GiB of available RAM. Measuring it costs
minutes; the Paddle and PyTorch candidates need a conversion step first.

## D-005 — Decoding budget
Greedy decoding, `max_new_tokens = 96`, stop on EOS (id 2). The decoder graph
has no KV cache, so every token is a full forward pass; 96 keeps the worst case
around 1.5 s per expression on this CPU while covering the median 24-character
label.

## D-006 — Only one model is measured in the spike
The spike is a time-boxed feasibility check, not Phase 2 of the plan. The other
candidates are assessed on license, size, format and availability, and marked
"not measured". No accuracy number in the reports is estimated.

## D-007 — Licenses are not a constraint during research (owner decision, 2026-11-28)
The owner said the license does not matter for now. Interpretation: models with
unclear or non-commercial terms may be downloaded and measured, and their code
may be vendored under `mathrecog_research/vendor/`, but no model weights or
vendored code are committed to the repository or shipped in a build. The
distribution decision is deferred to the owner and must be taken again before
any release. `reports/BLOCKERS.md` records it as deferred, not resolved.

## D-008 — The shipping renderer is a distance-field rasteriser
PIL's polyline rasteriser cannot be reproduced outside Cairo/PIL, so the shipping
path uses `src/render_df.py`: coverage = clamp(half_width + 0.5 - distance to the
nearest segment, 0, 1). It costs about one point of accuracy against PIL
(17% vs 18% on `test`, n=100) and makes the C++ port testable byte for byte.
Measured in `reports/render_sweep_df.json` and `eval_pix2text_int8_df.jsonl`.

## D-009 — Preprocessing is defined by an explicit algorithm, not by PIL
The published pipeline resizes with PIL BICUBIC, whose fixed-point coefficients
are not reproducible. `src/preprocess_ref.py` defines the resampler instead:
Catmull-Rom cubic (a = -0.5), half-pixel centres, edge clamping, four taps
accumulated left to right in float64, then (v/255 - 0.5)/0.5. Measured accuracy
with this path: 16% on `test` (n=100), against 17% for the PIL path. The 1-point
difference is the price of a definition the C++ runtime can match exactly.

## D-010 — Renderer and preprocessing produce float64, rounded once to uint8
Returning float32 from the field and then multiplying by 255 rounds twice, and a
handful of pixels land one grey level away from the C++ renderer. That was
enough to flip a token on 2 of 20 golden samples. Both sides now compute in
float64 and round once, at the uint8 cast. After the change the C++ render is
byte-identical on all 20 golden samples and the greedy decode matches Python
exactly.

## D-011 — Candidate 0 is a separate batch-of-one greedy pass
The measured 18% is greedy decoding. A batched decoder run can differ from a
single-row run in the last bit, and with an int8 model that flips tokens
(observed on 2 of 20 golden samples). The recognizer therefore decodes the
greedy path on its own and runs the beam search for the alternatives separately,
so the number in the reports describes the candidate the user sees first.
Cost: 0.37 s greedy + 0.5 s beam for top-3, measured in `docs/recognizer.md`.

## D-012 — `libmathrecog` links `libodecore`, not the other way round
The recognizer response carries `expr` and `parses`, so it calls
`ode_solve({"mode":"latex"})` and `{"mode":"parse"}`. `libodecore` stays free of
ONNX Runtime, which is the constraint in the plan; the reverse dependency is
fine because both libraries are always packaged together and the app already
loads both.

## D-013 — Test-time augmentation is rejected
Rendering the same ink at stroke widths 2.5, 3.0 and 3.5 and voting on the
merged candidate lists costs 5.9 s per formula (against 0.76 s for beam 3) and
does not raise the oracle: both are 20.2% on the domain slice. The first width
also decides the reported greedy result, and 2.5 px is 0.8 points worse than the
shipping 3.0 px. Measured in `reports/eval_boost_tta_summary.json`.

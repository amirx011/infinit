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

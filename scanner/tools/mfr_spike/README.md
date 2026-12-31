# Scanner v2 accuracy spike

Nothing here ships. This is the historical measurement gate that led to the
scanner's current on-device neural reader: an off-the-shelf formula recogniser
was run over our own labelled images and scored against the same ground truth
the former template-based scanner scored 12/12 on. The old template pipeline
has since been removed; the current scanner uses the bundled INT8 ONNX
encoder/decoder described in [`../../README.md`](../../README.md).

## Why

The outcome: the model reads every committed sample correctly except one
`-` read as `\cdot`,
so the replacement is worth pursuing, but the numbers are from 48 synthetic
images and must not be quoted as an accuracy guarantee.

## Setup

The weights are ~118 MB and never enter git; they live in
`$XDG_CACHE_HOME/infinit/mfr/<repo>/`.

```sh
python3 scanner/tools/mfr_spike/fetch_model.py
uv venv --python 3.12 /tmp/mfr-venv
uv pip install --python /tmp/mfr-venv/bin/python onnxruntime numpy pillow tokenizers
```

`pix2text-mfr` ships `encoder_model.onnx`, `decoder_model.onnx` and
`tokenizer.json` directly, so no PyTorch export is needed.

## Run

```sh
/tmp/mfr-venv/bin/python scanner/tools/mfr_spike/run_mfr.py            # beam 4
/tmp/mfr-venv/bin/python scanner/tools/mfr_spike/run_mfr.py --beam 1   # greedy
/tmp/mfr-venv/bin/python scanner/tools/mfr_spike/run_mfr.py --limit 4 --json /tmp/mfr.json
```

Cases come from two places:

- `scanner/dataset/manifest.json` — the 12 augmented images whose LaTeX truth
  backs `scanner/dataset/metrics.md`;
- `scanner/samples` scored against `samples_truth.json`, which mirrors the
  `EXPRESSIONS` tables in `make_samples.py` and `make_plain_samples.py`.

## Android

`android_bench.cpp` is the device bench: it normalises a pre-resized 384×384
RGB dump, runs the encoder once, then greedy decode until EOS, and prints
per-stage milliseconds plus the token ids. Weights go to the cache, never to
git.

```sh
python3 scanner/tools/mfr_spike/quantize.py     # INT8 pair, 118 MB -> 31 MB
```

## What `normalise()` does

Two readings that differ only in visual spelling score as equal, so the metric
measures recognition, not formatting: `\operatorname{sin}` == `\sin`,
`\mathrm{x}` == `x`, `f^{'}` == `f'`, `\begin{bmatrix}` == `\left[\begin{array}`,
row breaks before a closing delimiter, thin spaces and `\,`/`\!`. Nothing that
changes meaning is folded: an operator read as a different operator stays a
miss, which is why `plain_frac_like.png` (`-` read as `\cdot`) is reported.

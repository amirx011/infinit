# Scanner v2 accuracy spike

Nothing here ships. This is the measurement gate the scanner-v2 proposal has to
pass before the classical pipeline is touched: an off-the-shelf formula
recogniser is run over our own labelled images and scored against the same
ground truth the current scanner already scores 12/12 on.

## Why

`reports/scanner_v2_spike.md` records the outcome. The short version: the
model reads every committed sample correctly except one `-` read as `\cdot`,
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
git; the build and `adb` commands are in `reports/scanner_v2_android.md`.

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

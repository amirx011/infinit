#!/usr/bin/env bash
# Provide the INT8 formula-recognition weights in scanner/data/model_v2.
#
# The weights are build inputs, not source: 31 MB of ONNX is fetched and
# verified here, never committed.  They are published as the
# `scanner-model-v2-int8` release asset so a clean checkout (and CI) does not
# have to quantize the 118 MB fp32 pair.
#
#   scripts/common/fetch_scanner_model.sh
#
# If the release asset is unreachable, the script falls back to downloading the
# fp32 model from Hugging Face and quantizing it, which needs a Python with
# `onnxruntime` (set PYTHON to choose one).  The fallback is slower and larger
# on the wire but produces the same files.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEST="$ROOT/scanner/data/model_v2"
TAG="scanner-model-v2-int8"
REPO="amirx011/infinit"

ENCODER_SHA="bc981519ead2f17d9fac2b001cf525928f58fe86ba423dc607cfa068df9540d5"
DECODER_SHA="5dabf5feb176279b68839ab21988cd9919aa3ea9281e2764765f494d2e8e1868"
VOCAB_SHA="aa4f0f8d239b239f2f4119ac71c0d5974a569e44d412ac97fad247a1e08358e4"

mkdir -p "$DEST"

sha_of() { sha256sum "$1" | cut -d' ' -f1; }

present=1
for name in encoder_model.onnx decoder_model.onnx vocab.txt; do
  [[ -s "$DEST/$name" ]] || present=0
done
if (( present )); then
  if [[ "$(sha_of "$DEST/encoder_model.onnx")" == "$ENCODER_SHA" ]] &&
     [[ "$(sha_of "$DEST/decoder_model.onnx")" == "$DECODER_SHA" ]] &&
     [[ "$(sha_of "$DEST/vocab.txt")" == "$VOCAB_SHA" ]]; then
    echo "Formula weights already present and verified"
    exit 0
  fi
  echo "Existing weights do not match the expected checksums; downloading again" >&2
fi

url="https://github.com/$REPO/releases/download/$TAG"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

if curl -fL --retry 3 --connect-timeout 20 --max-time 1200 \
    -o "$tmp/encoder_model.onnx" "$url/encoder_model.onnx" &&
   curl -fL --retry 3 --connect-timeout 20 --max-time 1200 \
    -o "$tmp/decoder_model.onnx" "$url/decoder_model.onnx" &&
   curl -fL --retry 3 --connect-timeout 20 --max-time 1200 \
    -o "$tmp/vocab.txt" "$url/vocab.txt"; then
  verify() {
    local file="$1" want="$2"
    if [[ "$(sha_of "$file")" != "$want" ]]; then
      echo "$(basename "$file"): checksum mismatch" >&2
      return 1
    fi
  }
  verify "$tmp/encoder_model.onnx" "$ENCODER_SHA"
  verify "$tmp/decoder_model.onnx" "$DECODER_SHA"
  verify "$tmp/vocab.txt" "$VOCAB_SHA"
  cp "$tmp/encoder_model.onnx" "$tmp/decoder_model.onnx" "$tmp/vocab.txt" "$DEST/"
  echo "Formula weights: fetched and verified"
  ls -lh "$DEST"/*.onnx "$DEST"/vocab.txt
  exit 0
fi

echo "Release asset unreachable; falling back to fetch + quantize" >&2
PYTHON="${PYTHON:-python3}"
if ! "$PYTHON" -c 'import onnxruntime' 2>/dev/null; then
  venv_python="$ROOT/mathrecog_research/.venv/bin/python"
  if [[ -x "$venv_python" ]] && "$venv_python" -c 'import onnxruntime' 2>/dev/null; then
    PYTHON="$venv_python"
  else
    echo "A Python with onnxruntime is required for the fallback; set PYTHON." >&2
    exit 1
  fi
fi

"$PYTHON" "$ROOT/scanner/tools/mfr_spike/fetch_model.py"
"$PYTHON" "$ROOT/scanner/tools/mfr_spike/quantize.py"
cache="${XDG_CACHE_HOME:-$HOME/.cache}/infinit/mfr/breezedeus--pix2text-mfr-int8"
cp "$cache/encoder_model.onnx" "$cache/decoder_model.onnx" "$DEST/"

# vocab.txt is committed, so this only runs if someone removed it.  The model's
# vocabulary is one line per id with the raw token text.
if [[ ! -s "$DEST/vocab.txt" ]]; then
  (cd "$ROOT" && "$PYTHON" - <<'PY'
import json, pathlib
home = pathlib.Path.home()
source = (pathlib.Path.home() / ".cache/infinit/mfr/breezedeus--pix2text-mfr/tokenizer.json")
if not source.exists():
    source = home / ".cache/infinit/mfr/breezedeus--pix2text-mfr-int8/tokenizer.json"
data = json.loads(source.read_text())
vocab = data["model"]["vocab"]
tokens = [None] * len(vocab)
for token, index in vocab.items():
    tokens[index] = token
out = pathlib.Path("scanner/data/model_v2/vocab.txt")
out.write_text("".join(f"{i}\t{t}\n" for i, t in enumerate(tokens)))
print(f"wrote {out} ({len(tokens)} tokens)")
PY
  )
fi

if [[ "$(sha_of "$DEST/encoder_model.onnx")" != "$ENCODER_SHA" ]] ||
   [[ "$(sha_of "$DEST/decoder_model.onnx")" != "$DECODER_SHA" ]]; then
  echo "The local quantizer produced different weights than the measured pair." >&2
  echo "Use the release asset, or re-run the accuracy harness before shipping." >&2
  exit 1
fi
echo "Formula weights: quantized locally and verified"

#!/usr/bin/env bash
# Stage the formula-recognition weights as Flutter assets.
#
# The weights are fetched, never committed: 31 MB of INT8 ONNX is a build input
# like ONNX Runtime, not source.  With INFINIT_RECOGNIZER=1 this fails loudly when the
# model is missing, so a release cannot silently ship without the reader it was
# asked to include.  With the switch off it removes any stale copy; that build
# has no scanner, because there is no classical fallback.
#
#   INFINIT_RECOGNIZER=1 scripts/common/stage_scanner_model.sh
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SRC="$ROOT/scanner/data/model_v2"
DEST="$ROOT/app/assets/scanner/model_v2"

mkdir -p "$DEST"

if [[ "${INFINIT_RECOGNIZER:-0}" != 1 ]]; then
  rm -f "$DEST"/*.onnx "$DEST"/vocab.txt
  echo "Formula model: not staged (INFINIT_RECOGNIZER is off)"
  exit 0
fi

for name in encoder_model.onnx decoder_model.onnx vocab.txt; do
  if [[ ! -s "$SRC/$name" ]]; then
    echo "Formula weights missing; fetching them (one time, ~31 MB)..." >&2
    "$ROOT/scripts/common/fetch_scanner_model.sh"
    break
  fi
done

for name in encoder_model.onnx decoder_model.onnx vocab.txt; do
  if [[ ! -s "$SRC/$name" ]]; then
    cat >&2 <<EOF
Missing $SRC/$name.

The release asset is at:
  https://github.com/amirx011/infinit/releases/tag/scanner-model-v2-int8
or run:
  scripts/common/fetch_scanner_model.sh
EOF
    exit 1
  fi
done

cp "$SRC/encoder_model.onnx" "$SRC/decoder_model.onnx" "$SRC/vocab.txt" "$DEST/"
printf 'Formula model staged: %s\n' "$(du -sh "$DEST" | cut -f1)"

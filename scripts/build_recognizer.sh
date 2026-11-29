#!/usr/bin/env bash
# Build libmathrecog (the on-device formula recognizer) and its tests.
#
# The recognizer links ONNX Runtime and libodecore; both must exist first:
#   scripts/build_core.sh            # libodecore
#   scripts/fetch_onnxruntime.sh     # ONNX Runtime headers + library
#
# Set MATHRECOG_MODEL_DIR to the model folder (encoder_model.onnx,
# decoder_model.onnx, vocab.txt) when it is not in one of the searched places.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${MATHRECOG_BUILD_DIR:-$ROOT/recognizer/build}"
CONFIG="${MATHRECOG_CONFIG:-Release}"

if [[ ! -e "$ROOT/recognizer/third_party/onnxruntime/include/onnxruntime_cxx_api.h" ]]; then
  echo "ONNX Runtime headers are missing; run scripts/fetch_onnxruntime.sh" >&2
  exit 1
fi

if [[ ! -e "$ROOT/core/build/lib/libodecore.so" && ! -e "$ROOT/core/build/lib/libodecore.dylib" ]]; then
  echo "libodecore is missing; run scripts/build_core.sh first" >&2
  exit 1
fi

cmake -S "$ROOT/recognizer" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$CONFIG" "$@"
cmake --build "$BUILD_DIR" -j"$(nproc 2>/dev/null || echo 4)"

echo
echo "built:"
ls -la "$BUILD_DIR"/libmathrecog.so* 2>/dev/null || true

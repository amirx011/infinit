#!/usr/bin/env bash
# Run the scanner-v2 latency bench on a connected Android device.
#
#   scanner/tools/mfr_spike/run_android.sh <ort-lib-dir> <model-dir> [serial]
#
# <ort-lib-dir>   directory holding the arm64-v8a libonnxruntime.so
#                 (from onnxruntime-android's AAR, or onnxruntime-mobile's)
# <model-dir>     directory with encoder_model.onnx, decoder_model.onnx,
#                 tokenizer.json (the INT8 cache dir)
#
# Builds the bench with the NDK when BENCH is not set, pushes the weights to
# /data/local/tmp/mfr, runs every *.rgb in $RGB_DIR (default: alongside this
# script), and decodes the returned token ids on the host so the reading can be
# checked, not just the timing.
set -euo pipefail

ORT_DIR=${1:-${ORT_DIR:-}}
MODEL_DIR=${2:-${MODEL_DIR:-}}
if [ -z "$ORT_DIR" ] || [ -z "$MODEL_DIR" ]; then
  echo "usage: $0 <ort-lib-dir> <model-dir> [serial]" >&2
  exit 2
fi
SERIAL=${3:-}
ADB=(adb)
[ -n "$SERIAL" ] && ADB=(adb -s "$SERIAL")

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
NDK=${NDK:-$HOME/Android/Sdk/ndk/29.0.14206865}
BENCH=${BENCH:-/tmp/mfr_bench_arm64}
RGB_DIR=${RGB_DIR:-$HERE}
PY=${PY:-/tmp/opencode/spike-venv/bin/python}
REMOTE=/data/local/tmp/mfr
THREADS=${THREADS:-"1 2 4"}
RUNS=${RUNS:-3}
MODEL_EXT=${MODEL_EXT:-onnx}

# Accept either the extracted AAR root (headers/ + jni/arm64-v8a/) or the
# directory holding libonnxruntime.so next to a sibling headers/ dir.
if [ -d "$ORT_DIR/jni/arm64-v8a" ]; then
  ORT_LIB=$ORT_DIR/jni/arm64-v8a
  ORT_INC=$ORT_DIR/headers
else
  ORT_LIB=$ORT_DIR
  ORT_INC=$(cd "$ORT_DIR/.." && pwd)/headers
fi

if [ ! -x "$BENCH" ]; then
  "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android26-clang++" \
    -std=c++17 -O2 -I "$ORT_INC" "$HERE/android_bench.cpp" \
    -o "$BENCH" -L "$ORT_LIB" -lonnxruntime
fi

"${ADB[@]}" shell rm -rf "$REMOTE"
"${ADB[@]}" shell mkdir -p "$REMOTE"
"${ADB[@]}" push "$BENCH" "$REMOTE/mfr_bench" >/dev/null
"${ADB[@]}" push "$ORT_LIB/libonnxruntime.so" \
  "$MODEL_DIR/encoder_model.$MODEL_EXT" "$MODEL_DIR/decoder_model.$MODEL_EXT" "$REMOTE/" >/dev/null
"${ADB[@]}" shell chmod 755 "$REMOTE/mfr_bench"
# onnxruntime-android links the shared C++ runtime the same way the AAR does.
STL_LIB=$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so
if [ -f "$STL_LIB" ]; then
  "${ADB[@]}" push "$STL_LIB" "$REMOTE/" >/dev/null
fi
for f in "$RGB_DIR"/*.rgb; do
  "${ADB[@]}" push "$f" "$REMOTE/" >/dev/null
done

echo "device: $("${ADB[@]}" shell getprop ro.product.model | tr -d '\r')"
echo "abi:    $("${ADB[@]}" shell getprop ro.product.cpu.abi | tr -d '\r')"
echo "cores:  $("${ADB[@]}" shell nproc | tr -d '\r')"

for rgb in "$RGB_DIR"/*.rgb; do
  name=$(basename "$rgb" .rgb)
  for t in $THREADS; do
    line=$("${ADB[@]}" shell "cd $REMOTE && LD_LIBRARY_PATH=. ./mfr_bench encoder_model.$MODEL_EXT decoder_model.$MODEL_EXT $(basename "$rgb") $t $RUNS" | tr -d '\r')
    echo "$name threads=$t $line"
  done
done | tee /tmp/mfr_android.out

if [ -x "$PY" ]; then
  "$PY" - "$MODEL_DIR" /tmp/mfr_android.out <<'PY'
import json, sys
from tokenizers import Tokenizer

model_dir, log = sys.argv[1], sys.argv[2]
tok = Tokenizer.from_file(f"{model_dir}/tokenizer.json")
for line in open(log):
    body = line[line.index("{"):]
    row = json.loads(body)
    ids = row.pop("ids")
    print(line.split(" {")[0], "|", tok.decode(ids, skip_special_tokens=True))
PY
fi

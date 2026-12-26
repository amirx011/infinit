#!/usr/bin/env bash
# Build the native exact-ODE engine.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

BUILD_DIR="${BUILD_DIR:-$ROOT/core/build}"
BUILD_TYPE="${BUILD_TYPE:-Release}"

CMAKE_ARGS=()
# The recognizer is the only reader; Linux builds it in by default.  Set
# INFINIT_RECOGNIZER=0 only for a deliberate scanner-free build.
if [[ "${INFINIT_RECOGNIZER:-1}" == 1 ]]; then
  CMAKE_ARGS+=(-DODE_SCANNER_ONNX=ON
               -DONNXRUNTIME_ROOT="${ONNXRUNTIME_ROOT:-$ROOT/scanner/third_party/onnxruntime}")
else
  # Without this, a build directory configured once with the recognizer keeps
  # its cached ONNXRUNTIME_* paths and links the engine even when it is off.
  CMAKE_ARGS+=(-DODE_SCANNER_ONNX=OFF)
fi
if [[ -n "${INFINIT_BENCHMARK_DIR:-}" ]]; then
  CMAKE_ARGS+=(-DINFINIT_BENCHMARK_DIR="$INFINIT_BENCHMARK_DIR")
fi

cmake -S "$ROOT/core" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DODE_BUILD_TESTS="${ODE_BUILD_TESTS:-ON}" \
  -DODE_BUILD_BENCHMARKS="${ODE_BUILD_BENCHMARKS:-OFF}" \
  -DODE_SCANNER="${ODE_SCANNER:-ON}" \
  -DODE_SCANNER_VIDEO="${ODE_SCANNER_VIDEO:-ON}" \
  "${CMAKE_ARGS[@]}"
cmake --build "$BUILD_DIR" -j "${JOBS:-$(nproc)}"

echo
echo "Core built:"
echo "  static:  $BUILD_DIR/libodecore.a"
echo "  shared:  $BUILD_DIR/lib/libodecore.so"

#!/usr/bin/env bash
# Fetch the Android ONNX Runtime libraries used by libmathrecog.
#
#   scripts/fetch_onnxruntime_android.sh [version]
#
# Microsoft publishes the Android build as an AAR on Maven Central.  The AAR
# also carries the headers, so a machine that only builds Android does not need
# the desktop package.  Everything lands in
# recognizer/third_party/onnxruntime/android/<abi>/.
set -euo pipefail

VERSION="${1:-1.32.0}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEST="$ROOT/recognizer/third_party/onnxruntime/android"
HEADERS="$ROOT/recognizer/third_party/onnxruntime/include"

ABIS=(arm64-v8a armeabi-v7a x86_64)
missing=0
for abi in "${ABIS[@]}"; do
  [[ -s "$DEST/$abi/libonnxruntime.so" ]] || missing=1
done
if (( ! missing )) && [[ -s "$HEADERS/onnxruntime_cxx_api.h" ]]; then
  echo "ONNX Runtime Android ${VERSION} already present"
  exit 0
fi

url="https://repo1.maven.org/maven2/com/microsoft/onnxruntime/onnxruntime-android/${VERSION}/onnxruntime-android-${VERSION}.aar"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

echo "downloading $url"
curl -fL --retry 3 --connect-timeout 20 --max-time 1200 -o "$tmp/ort.aar" "$url"
unzip -q "$tmp/ort.aar" -d "$tmp/aar"

mkdir -p "$HEADERS"
cp "$tmp/aar/headers/"*.h "$HEADERS/"
for abi in "${ABIS[@]}"; do
  src="$tmp/aar/jni/$abi/libonnxruntime.so"
  if [[ ! -s "$src" ]]; then
    echo "the AAR has no libonnxruntime.so for $abi" >&2
    exit 1
  fi
  mkdir -p "$DEST/$abi"
  cp "$src" "$DEST/$abi/libonnxruntime.so"
done

echo
ls -lh "$DEST"/*/libonnxruntime.so

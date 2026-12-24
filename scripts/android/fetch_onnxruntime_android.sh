#!/usr/bin/env bash
# Fetch the Android ONNX Runtime libraries used by the formula recognizer.
#
#   scripts/android/fetch_onnxruntime_android.sh [version]
#
# Microsoft publishes the Android build as an AAR on Maven Central.  The AAR
# carries the headers and one libonnxruntime.so per ABI.  Everything lands in
# scanner/third_party/onnxruntime/{include,android/<abi>}.
set -euo pipefail

VERSION="${1:-1.32.0}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEST="$ROOT/scanner/third_party/onnxruntime/android"
HEADERS="$ROOT/scanner/third_party/onnxruntime/include"

# Must match docs/compliance/third_party_manifest.json (ONNX Runtime checksums).
EXPECTED_AAR_SHA256="8e8dbb412ed4939675a157702f0c1e3621b436a645af7f7244536ac20bfad628"
if [[ "$VERSION" != "1.32.0" ]]; then
  echo "no pinned ONNX Runtime AAR SHA-256 for $VERSION; update the script and docs/compliance/third_party_manifest.json" >&2
  exit 1
fi

ABIS=(arm64-v8a x86_64)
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
if ! printf '%s  %s\n' "$EXPECTED_AAR_SHA256" "$tmp/ort.aar" | sha256sum -c -; then
  echo "ONNX Runtime AAR checksum mismatch; refusing to extract" >&2
  exit 1
fi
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

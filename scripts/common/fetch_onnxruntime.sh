#!/usr/bin/env bash
# Fetch ONNX Runtime headers and library into scanner/third_party/onnxruntime.
#
# ONNX Runtime is a build input, not a checked-in dependency: its shared library
# is tens of megabytes and differs per platform, so the repository only keeps
# this script and the version number.
#
#   scripts/common/fetch_onnxruntime.sh [version] [platform]
#
# platform defaults to "linux-x64".  Android uses
# scripts/android/fetch_onnxruntime_android.sh instead.
set -euo pipefail

VERSION="${1:-1.32.0}"
PLATFORM="${2:-linux-x64}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEST="$ROOT/scanner/third_party/onnxruntime"

# Must match docs/compliance/third_party_manifest.json (ONNX Runtime checksums).
EXPECTED_TARBALL_SHA256="bb169b7e374731730d2ae406fb39de7be4b315f413a9132efe896261c31bb503"
if [[ "$VERSION" != "1.32.0" || "$PLATFORM" != "linux-x64" ]]; then
  echo "no pinned ONNX Runtime SHA-256 for $PLATFORM $VERSION; update the script and docs/compliance/third_party_manifest.json" >&2
  exit 1
fi

mkdir -p "$DEST/include" "$DEST/lib"

# A machine that already staged the runtime (or a checkout warmed by CI) should
# not hit the network again; a failed download here would abort the build for no
# reason.  FORCE_FETCH=1 replaces the staged copy.
if [[ -e "$DEST/lib/libonnxruntime.so" &&
      -e "$DEST/include/onnxruntime_cxx_api.h" &&
      "${FORCE_FETCH:-0}" != 1 ]]; then
  echo "ONNX Runtime already staged in $DEST (FORCE_FETCH=1 to replace)"
  exit 0
fi

echo "== ONNX Runtime $VERSION ($PLATFORM) =="

fetch_tarball() {
  local url="https://github.com/microsoft/onnxruntime/releases/download/v${VERSION}/onnxruntime-${PLATFORM}-${VERSION}.tgz"
  local tmp
  tmp="$(mktemp -d)"
  echo "downloading $url"
  if ! curl -fL --retry 3 --connect-timeout 20 --max-time 900 -o "$tmp/ort.tgz" "$url"; then
    rm -rf "$tmp"
    return 1
  fi
  if ! printf '%s  %s\n' "$EXPECTED_TARBALL_SHA256" "$tmp/ort.tgz" | sha256sum -c -; then
    echo "ONNX Runtime tarball checksum mismatch; refusing to extract" >&2
    rm -rf "$tmp"
    exit 1
  fi
  tar -xzf "$tmp/ort.tgz" -C "$tmp"
  local extracted="$tmp/onnxruntime-${PLATFORM}-${VERSION}"
  if [[ ! -d "$extracted" ]]; then
    rm -rf "$tmp"
    return 1
  fi
  cp "$extracted"/include/*.h "$DEST/include/"
  cp -a "$extracted"/lib/* "$DEST/lib/"
  rm -rf "$tmp"
  return 0
}

# Fail closed: never fall back to unverified mirrors or wheels without a
# pinned SHA-256 digest recorded in docs/compliance/third_party_manifest.json.
if ! fetch_tarball; then
  echo "ONNX Runtime release tarball fetch failed; refusing unverified fallback" >&2
  exit 1
fi

echo
echo "headers: $(ls "$DEST"/include/*.h | wc -l) file(s)"
ls -la "$DEST/lib"
echo "done"

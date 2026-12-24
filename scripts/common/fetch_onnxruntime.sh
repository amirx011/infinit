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

fetch_fallback() {
  # No release asset (or no network to GitHub): take the headers from the
  # source mirror and the shared library out of the Python wheel, which is
  # built for the same CPU architecture.
  local headers=(
    onnxruntime_c_api.h onnxruntime_cxx_api.h onnxruntime_cxx_inline.h
    onnxruntime_float16.h onnxruntime_error_code.h onnxruntime_ep_c_api.h
  )
  for h in "${headers[@]}"; do
    echo "downloading header $h"
    curl -fsSL --retry 3 --connect-timeout 20 --max-time 120 \
      -o "$DEST/include/$h" \
      "https://cdn.jsdelivr.net/gh/microsoft/onnxruntime@v${VERSION}/include/onnxruntime/core/session/$h"
  done

  local wheel_url
  wheel_url="$(python3 - "$VERSION" <<'PY'
import json, sys, urllib.request
version = sys.argv[1]
data = json.load(urllib.request.urlopen("https://pypi.org/pypi/onnxruntime/json", timeout=60))
for f in data["releases"][version]:
    name = f["filename"]
    if "manylinux" in name and "x86_64" in name and "cp312" in name:
        print(f["url"])
        break
PY
)"
  if [[ -z "$wheel_url" ]]; then
    echo "no manylinux x86_64 cp312 wheel found for $VERSION" >&2
    return 1
  fi
  local tmp
  tmp="$(mktemp -d)"
  echo "downloading wheel"
  curl -fL --retry 3 --connect-timeout 20 --max-time 900 -o "$tmp/ort.whl" "$wheel_url"
  python3 - "$tmp/ort.whl" "$DEST/lib" <<'PY'
import sys, zipfile, pathlib
wheel, dest = sys.argv[1], pathlib.Path(sys.argv[2])
with zipfile.ZipFile(wheel) as z:
    for name in z.namelist():
        base = pathlib.PurePosixPath(name).name
        if base.startswith("libonnxruntime.so"):
            (dest / base).write_bytes(z.read(name))
            (dest / base).chmod(0o755)
PY
  rm -rf "$tmp"
  local lib
  lib="$(ls "$DEST"/lib/libonnxruntime.so.* 2>/dev/null | head -1 || true)"
  if [[ -z "$lib" ]]; then
    echo "the wheel did not contain libonnxruntime.so" >&2
    return 1
  fi
  ln -sf "$(basename "$lib")" "$DEST/lib/libonnxruntime.so"
  ln -sf "$(basename "$lib")" "$DEST/lib/libonnxruntime.so.1"
  return 0
}

if ! fetch_tarball; then
  echo "release asset unavailable, falling back to the source mirror and the wheel"
  fetch_fallback
fi

echo
echo "headers: $(ls "$DEST"/include/*.h | wc -l) file(s)"
ls -la "$DEST/lib"
echo "done"

#!/usr/bin/env bash
# Fetch and verify the pinned Google Benchmark source tarball for Nightly CI.
#
# Usage: scripts/audit/fetch_benchmark.sh [--dest DIR]
# Prints the verified source directory on the last line of stdout.
# The archive is ~296 KB (well below the 50 MB transfer threshold).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
COMMIT="44fe2bc08fd94dc07c531b8aa8c839e49f1314fc"
VERSION="1.10.0"
URL="https://codeload.github.com/google/benchmark/tar.gz/${COMMIT}"
SHA256="3cb3aad265e0e57edde2ee1cf1581af40012bc8e543fc291029e348d7ad60d3b"

DEST="${HOME}/.cache/infinit/benchmark-${COMMIT}"
while [[ $# -gt 0 ]]; do
  case "$1" in
    --dest) DEST="$2"; shift 2 ;;
    *) echo "usage: $0 [--dest DIR]" >&2; exit 2 ;;
  esac
done

SRC="${DEST}/source"
STAMP="${DEST}/.infinit-benchmark.stamp"
EXPECTED_STAMP="version=${VERSION} commit=${COMMIT} sha256=${SHA256}"

if [[ -f "${SRC}/CMakeLists.txt" && -f "$STAMP" ]]; then
  actual_stamp="$(cat "$STAMP")"
  if [[ "$actual_stamp" == "$EXPECTED_STAMP" ]] && \
     grep -q "project *(benchmark VERSION ${VERSION}" "${SRC}/CMakeLists.txt"; then
    echo "fetch_benchmark: using verified cache ${SRC}" >&2
    echo "$SRC"
    exit 0
  fi
  echo "fetch_benchmark: cache stamp/version mismatch; refreshing" >&2
fi

mkdir -p "$DEST"
ARCHIVE="${DEST}/benchmark-${COMMIT}.tar.gz"
if [[ ! -f "$ARCHIVE" ]] || \
   [[ "$(sha256sum "$ARCHIVE" 2>/dev/null | awk '{print $1}')" != "$SHA256" ]]; then
  tmp="${ARCHIVE}.tmp"
  if command -v curl >/dev/null 2>&1; then
    curl -fsSL -o "$tmp" "$URL"
  elif command -v wget >/dev/null 2>&1; then
    wget -q -O "$tmp" "$URL"
  else
    echo "fetch_benchmark: curl or wget is required" >&2
    exit 2
  fi
  actual="$(sha256sum "$tmp" | awk '{print $1}')"
  if [[ "$actual" != "$SHA256" ]]; then
    rm -f "$tmp"
    echo "fetch_benchmark: SHA-256 mismatch for ${URL}" >&2
    echo "  expected ${SHA256}" >&2
    echo "  actual   ${actual}" >&2
    exit 1
  fi
  mv "$tmp" "$ARCHIVE"
fi
if [[ "$(sha256sum "$ARCHIVE" | awk '{print $1}')" != "$SHA256" ]]; then
  echo "fetch_benchmark: cached archive failed SHA-256 verification" >&2
  exit 1
fi

rm -rf "$SRC" "$DEST/extract"
mkdir -p "$DEST/extract"
tar -xzf "$ARCHIVE" -C "$DEST/extract"
inner="$(find "$DEST/extract" -mindepth 1 -maxdepth 1 -type d | head -1)"
if [[ -z "$inner" || ! -f "${inner}/CMakeLists.txt" ]]; then
  echo "fetch_benchmark: archive has no CMakeLists.txt" >&2
  exit 1
fi
if ! grep -q "project *(benchmark VERSION ${VERSION}" "${inner}/CMakeLists.txt"; then
  echo "fetch_benchmark: archive version is not ${VERSION}" >&2
  exit 1
fi
mv "$inner" "$SRC"
rm -rf "$DEST/extract"
printf '%s\n' "$EXPECTED_STAMP" > "$STAMP"
echo "fetch_benchmark: verified ${URL} (${SHA256})" >&2
echo "$SRC"

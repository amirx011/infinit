#!/usr/bin/env bash
# Generate SPDX and/or CycloneDX SBOMs with pinned Syft (Apache-2.0).
#
#   scripts/audit/generate_sbom.sh --target . --spdx infinit.spdx.json
#   scripts/audit/generate_sbom.sh --target dist --version 1.1.8 \
#     --spdx dist/infinit-1.1.9.spdx.json \
#     --cyclonedx dist/infinit-1.1.9.cdx.json
#
# The Syft release tarball is downloaded from GitHub, verified against the
# pinned SHA-256 and extracted into a cache directory.  Set INFINIT_SYFT_BIN
# to an already extracted, locally verified Syft binary for offline runs; its
# reported version must still match the pin below.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

SYFT_VERSION="1.58.0"
SYFT_SHA256="8bf6b1b9f1cd0b9eaca595f8f4b45f5d2815850a5b0f78d31fac0023772d24e8"
SYFT_URL="https://github.com/anchore/syft/releases/download/v${SYFT_VERSION}/syft_${SYFT_VERSION}_linux_amd64.tar.gz"

TARGET="."
SOURCE_NAME="infinit"
SOURCE_VERSION="$(sed -n 's/^version:[[:space:]]*//p' "$ROOT/app/pubspec.yaml" | head -1)"
SPDX=""
CDX=""

usage() {
  sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --target) TARGET="$2"; shift 2 ;;
    --name) SOURCE_NAME="$2"; shift 2 ;;
    --version) SOURCE_VERSION="$2"; shift 2 ;;
    --spdx) SPDX="$2"; shift 2 ;;
    --cyclonedx) CDX="$2"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "generate_sbom: unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

[[ -e "$TARGET" ]] || { echo "generate_sbom: target not found: $TARGET" >&2; exit 1; }
if [[ -z "$SPDX" && -z "$CDX" ]]; then
  echo "generate_sbom: pass --spdx and/or --cyclonedx" >&2
  exit 2
fi
if [[ -z "$SOURCE_VERSION" ]]; then
  echo "generate_sbom: could not determine source version" >&2
  exit 1
fi

if [[ -n "${INFINIT_SYFT_BIN:-}" ]]; then
  SYFT="$INFINIT_SYFT_BIN"
else
  CACHE="${INFINIT_SYFT_CACHE:-${RUNNER_TEMP:-/tmp}/infinit-syft-${SYFT_VERSION}}"
  ARCHIVE="$CACHE/syft_${SYFT_VERSION}_linux_amd64.tar.gz"
  mkdir -p "$CACHE"
  if [[ ! -f "$ARCHIVE" ]]; then
    curl -fsSL --retry 3 -o "$ARCHIVE.part" "$SYFT_URL"
    mv "$ARCHIVE.part" "$ARCHIVE"
  fi
  printf '%s  %s\n' "$SYFT_SHA256" "$ARCHIVE" | sha256sum -c -
  if [[ ! -x "$CACHE/syft" ]]; then
    tar -xzf "$ARCHIVE" -C "$CACHE" syft
  fi
  SYFT="$CACHE/syft"
fi

[[ -x "$SYFT" ]] || { echo "generate_sbom: Syft binary not executable: $SYFT" >&2; exit 1; }
version_out="$("$SYFT" version 2>/dev/null || true)"
if ! grep -q "Version:[[:space:]]*${SYFT_VERSION}\$" <<<"$version_out"; then
  echo "generate_sbom: expected Syft ${SYFT_VERSION}, got: ${version_out:-unknown}" >&2
  exit 1
fi

outputs=()
if [[ -n "$SPDX" ]]; then
  mkdir -p "$(dirname "$SPDX")"
  outputs+=(-o "spdx-json=$SPDX")
fi
if [[ -n "$CDX" ]]; then
  mkdir -p "$(dirname "$CDX")"
  outputs+=(-o "cyclonedx-json=$CDX")
fi

excludes=()
if [[ "$TARGET" == "." || "$TARGET" == "$ROOT" ]]; then
  # Git-ignored build output directories must not pollute source-tree SBOMs.
  excludes+=(--exclude "./dist/**" --exclude "./release/**")
fi

"$SYFT" scan "dir:$TARGET" \
  --source-name "$SOURCE_NAME" \
  --source-version "$SOURCE_VERSION" \
  ${excludes[@]+"${excludes[@]}"} \
  -q "${outputs[@]}"

if [[ -n "$SPDX" && ! -s "$SPDX" ]]; then
  echo "generate_sbom: SPDX output was not written: $SPDX" >&2
  exit 1
fi
if [[ -n "$CDX" && ! -s "$CDX" ]]; then
  echo "generate_sbom: CycloneDX output was not written: $CDX" >&2
  exit 1
fi

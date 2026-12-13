#!/usr/bin/env bash
# Guards the generated study library that ships inside the app.
#
# The source is private; this repo only sees the staged artifact. The check
# proves the artifact is the real library (not the public-build placeholder),
# is big enough to hold 25 articles, and references no external host except the
# standard MathML/SVG namespaces and React's offline error-decoder string.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ASSET="$ROOT/app/assets/study/study_site.html"
MIN_BYTES=$((900 * 1024))

sha256() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | awk '{print $1}'
  else
    shasum -a 256 "$1" | awk '{print $1}'
  fi
}

if [ ! -f "$ASSET" ]; then
  if [ "${RELEASE:-0}" = "1" ]; then
    echo "error: the study library is not staged and RELEASE=1" >&2
    exit 1
  fi
  echo "skip: study library not staged"
  exit 0
fi

if grep -q 'name="infinit-placeholder"' "$ASSET"; then
  if [ "${RELEASE:-0}" = "1" ]; then
    echo "error: the placeholder is staged in a release build" >&2
    exit 1
  fi
  echo "skip: study library placeholder"
  exit 0
fi

bytes="$(wc -c <"$ASSET" | tr -d ' ')"
if [ "$bytes" -lt "$MIN_BYTES" ]; then
  echo "error: study library is only $bytes bytes (< $MIN_BYTES)" >&2
  exit 1
fi
if ! grep -q 'id="root"' "$ASSET"; then
  echo "error: study library has no #root element" >&2
  exit 1
fi
if ! grep -q 'Twenty-five self-contained' "$ASSET"; then
  echo "error: study library is missing the 25-article description" >&2
  exit 1
fi

urls="$(grep -oE 'https?://[^"<> \\]+' "$ASSET" | sort -u || true)"
bad=0
while IFS= read -r url; do
  [ -n "$url" ] || continue
  case "$url" in
    http://www.w3.org/*) ;;
    https://reactjs.org/docs/error-decoder.html?invariant=) ;;
    *)
      echo "error: external URL in the study library: $url" >&2
      bad=1
      ;;
  esac
done <<<"$urls"
if [ "$bad" -ne 0 ]; then
  exit 1
fi

echo "study library ok: $bytes bytes, sha256 $(sha256 "$ASSET")"

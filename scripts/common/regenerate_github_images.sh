#!/usr/bin/env bash
# Rebuild the dark English GitHub images: the README hero, the dark phone
# pair and the eleven-shot gallery under docs/images/github.
#
#   scripts/common/regenerate_github_images.sh
#
# INFINIT_REPO points at another checkout and FLUTTER_SDK at another Flutter.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

if [[ -n "${FLUTTER_SDK:-}" ]]; then
  FLUTTER_BIN="$FLUTTER_SDK/bin"
elif FLUTTER_PATH="$(command -v flutter)"; then
  FLUTTER_BIN="$(dirname "$FLUTTER_PATH")"
elif [[ -x "$HOME/flutter/bin/flutter" ]]; then
  FLUTTER_BIN="$HOME/flutter/bin"
else
  echo "Flutter not found; set FLUTTER_SDK." >&2
  exit 1
fi
export PATH="$FLUTTER_BIN:$PATH"

ORT="$ROOT/scanner/third_party/onnxruntime/lib"
if [[ -d "$ORT" ]]; then
  export LD_LIBRARY_PATH="$ORT${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

echo "Flutter: $("$FLUTTER_BIN/flutter" --version | head -1)"

cd "$ROOT/app"
INFINIT_CAPTURE=1 "$FLUTTER_BIN/flutter" test --no-pub test/store_screens_test.dart
cd "$ROOT"
python3 scripts/common/make_github_assets.py

echo "GitHub images rebuilt in docs/images."

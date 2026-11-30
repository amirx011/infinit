#!/usr/bin/env bash
# Fail on a new TODO/FIXME/XXX in shipping code.  "placeholder" is a real
# identifier in the catalogue and layout code, so it is not a marker.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
if grep -rn -E '\b(TODO|FIXME|XXX)\b' "$ROOT/app/lib" "$ROOT/core/src" \
     --include=*.dart --include=*.cpp --include=*.hpp --include=*.h; then
  echo "check_todos: shipping code contains a TODO/FIXME/XXX" >&2
  exit 1
fi
echo "check_todos: OK"

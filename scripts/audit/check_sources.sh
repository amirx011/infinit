#!/usr/bin/env bash
# Implementation code lives in real translation units: `.cpp` with an internal
# `.hpp` next to it, not `.inc` fragments.  The single exception is the sweep
# test fixture, which is included by one test source only.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ALLOWED="core/test/sweep_cases.inc"

files=()
if git -C "$ROOT" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
  while IFS= read -r file; do
    if [[ -f "$ROOT/$file" ]]; then files+=("$file"); fi
  done < <(git -C "$ROOT" ls-files --cached --others --exclude-standard -- '*.inc')
else
  while IFS= read -r file; do
    files+=("${file#"$ROOT"/}")
  done < <(find "$ROOT" \
      \( -path "$ROOT/.git" -o -path "$ROOT/core/build*" -o -path "$ROOT/app/build" \
         -o -path "$ROOT/app/.dart_tool" -o -path "$ROOT/dist" -o -path "$ROOT/release" \
         -o -path "*/.venv" \) -prune -o -type f -name '*.inc' -print)
fi

bad=()
for file in "${files[@]}"; do
  [[ "$file" == "$ALLOWED" ]] || bad+=("$file")
done

if (( ${#bad[@]} > 0 )); then
  echo "check_sources: implementation fragments must be .cpp/.hpp, found:" >&2
  printf '  %s\n' "${bad[@]}" >&2
  exit 1
fi

echo "check_sources: OK (only $ALLOWED)"

#!/usr/bin/env bash
# Guard: the retired product name must not return to current sources, docs,
# scripts or translations. Historical archives and the legacy signing DN are
# documented exceptions.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

bad=0
while IFS= read -r hit; do
  [[ -n "$hit" ]] || continue
  file="${hit%%:*}"
  rest="${hit#*:}"
  if [[ "$file" == "AGENTS.md" && "$rest" == *"infinit-lab-skill"* ]]; then
    continue
  fi
  if [[ "$file" == "docs/store/upload.md" && "$rest" == *"CN=Infinit Lab"* ]]; then
    continue
  fi
  printf 'check_brand: retired brand: %s\n' "$hit" >&2
  bad=1
done < <(git grep -nE 'Infinit[ _-]?Lab|infinit[_-]lab|InfinitLab' -- . \
  ':!docs/infinit-docs' ':!docs/ui' ':!reports' ':!mathrecog_research' \
  ':!docs/plans' ':!docs/scanner/classical-plan.md' \
  ':!scripts/audit/check_brand.sh' || true)

[[ "$bad" -eq 0 ]] || exit 1
echo "check_brand: OK"

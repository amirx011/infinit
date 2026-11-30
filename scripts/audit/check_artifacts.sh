#!/usr/bin/env bash
# Artifact names are a single source of truth too.  Ignored local builds under
# release/ often predate the current version, so a mismatch is a warning by
# default; --strict (used by release CI) turns it into a failure.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
VERSION="$(sed -n 's/^version: \([^+]*\).*/\1/p' "$ROOT/app/pubspec.yaml")"
[[ -n "$VERSION" ]] || { echo "check_artifacts: no version in pubspec.yaml" >&2; exit 1; }
STRICT=0
[[ "${1:-}" == "--strict" ]] && STRICT=1
problems=0

if [[ -d "$ROOT/release" ]]; then
  while IFS= read -r artifact; do
    name="$(basename "$artifact")"
    [[ "$name" =~ [0-9]+\.[0-9]+\.[0-9]+ ]] || continue
    if [[ "$name" != *"$VERSION"* ]]; then
      echo "check_artifacts: stale local artifact $name (expected $VERSION)" >&2
      problems=$((problems + 1))
    fi
  done < <(find "$ROOT/release" -maxdepth 1 -type f)
fi

if [[ $problems -eq 0 ]]; then
  echo "check_artifacts: OK ($VERSION)"
elif [[ $STRICT -eq 1 ]]; then
  exit 1
else
  echo "check_artifacts: $problems warning(s); run with --strict before a release"
fi

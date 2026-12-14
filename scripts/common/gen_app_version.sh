#!/usr/bin/env bash
# Generate app/lib/src/app_version.dart from app/pubspec.yaml.
#
# The pubspec is the single source of truth for the application version.  The
# Flutter code must never carry a hard-coded copy, because the Settings/About
# screen and the licence page then drift from the package that was actually
# built.
#
#   scripts/common/gen_app_version.sh           # rewrite the generated file
#   scripts/common/gen_app_version.sh --check   # fail when the file is stale
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
pubspec="$root/app/pubspec.yaml"
target="$root/app/lib/src/app_version.dart"

version="$(sed -n 's/^version:[[:space:]]*//p' "$pubspec" | head -n 1 | tr -d '\r')"
if [[ -z "$version" ]]; then
  echo "gen_app_version: app/pubspec.yaml has no version line" >&2
  exit 1
fi

name="${version%%+*}"
build="${version#*+}"
if [[ "$build" == "$version" ]]; then
  build=0
fi

generated="$(mktemp)"
trap 'rm -f "$generated"' EXIT
cat > "$generated" <<EOF
// Generated from app/pubspec.yaml by scripts/common/gen_app_version.sh.
// Do not edit by hand: run the script after bumping the version.
const String kAppVersion = '$name';
const int kAppBuildNumber = $build;
EOF

if [[ "${1:-}" == "--check" ]]; then
  if ! diff -u "$target" "$generated" > /dev/null; then
    echo "gen_app_version: $target is stale; run scripts/common/gen_app_version.sh" >&2
    diff -u "$target" "$generated" >&2 || true
    exit 1
  fi
  echo "app version $name+$build is in sync"
  exit 0
fi

cp "$generated" "$target"
echo "wrote $target ($name+$build)"

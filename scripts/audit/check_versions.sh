#!/usr/bin/env bash
# Guard: the app version has exactly one source, app/pubspec.yaml.
#
# Fails when
#   1. the generated Dart copy (app/lib/src/app_version.dart) is out of date,
#   2. a release file name in docs/scripts names a different app version,
#   3. a Dart file hard-codes an app version string,
#   4. the engine version disagrees between the C++ header/CMake and the code.
#
# Allowed exceptions (documented here on purpose):
#   - the engine version (core/) is independent of the app version and is shown
#     in the UI as "Engine version";
#   - dependency versions in pubspec.yaml / package files;
#   - Flutter template fallbacks in app/windows/runner/Runner.rc, which are
#     overridden by FLUTTER_VERSION at build time.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

fail=0
note() { printf '  %s\n' "$*"; }
bad() { printf '  FAIL: %s\n' "$*" >&2; fail=1; }

APP_VERSION="$(sed -n 's/^version:[[:space:]]*\([^+]*\).*/\1/p' app/pubspec.yaml | head -n1 | tr -d '[:space:]')"
APP_BUILD="$(sed -n 's/^version:[^{]*+\([0-9]*\).*/\1/p' app/pubspec.yaml | head -n1 | tr -d '[:space:]')"
[[ -n "$APP_VERSION" ]] || { echo "no version in app/pubspec.yaml" >&2; exit 1; }
echo "app version: $APP_VERSION+$APP_BUILD"

echo "1. generated Dart copy"
GEN=app/lib/src/app_version.dart
if [[ ! -f "$GEN" ]]; then
  bad "$GEN is missing (run scripts/common/gen_app_version.sh)"
else
  grep -q "kAppVersion = '$APP_VERSION';" "$GEN" || bad "$GEN does not match $APP_VERSION"
  grep -q "kAppBuildNumber = $APP_BUILD;" "$GEN" || bad "$GEN build number does not match $APP_BUILD"
fi

echo "2. release file names in docs and scripts"
while IFS=: read -r file line text; do
  name_version="$(printf '%s' "$text" | sed -n 's/.*infinit-lab-\([0-9][0-9.]*\)-.*/\1/p')"
  [[ -n "$name_version" ]] || continue
  if [[ "$name_version" != "$APP_VERSION" ]]; then
    bad "$file:$line names $name_version but pubspec is $APP_VERSION"
  fi
done < <(grep -rn "infinit-lab-[0-9]" --include=*.md --include=*.sh --include=*.txt . \
           --exclude-dir=reports --exclude-dir=mathrecog_research --exclude-dir=.git || true)

echo "3. hard-coded app versions in Dart"
if grep -rnE "'[0-9]+\.[0-9]+\.[0-9]+(\+[0-9]+)?'" app/lib --include=*.dart | grep -v "app_version.dart"; then
  bad "a Dart file hard-codes a version string (use kAppVersion/kAppVersionLabel)"
else
  note "none"
fi

echo "4. engine version agrees between CMake, header and code"
CM="$(sed -n 's/.*project(odecore VERSION \([0-9.]*\).*/\1/p' core/CMakeLists.txt)"
API="$(sed -n 's/.*ode_core_version(void) { return "\([0-9.]*\)".*/\1/p' core/src/api/api.cpp)"
if [[ -z "$CM" || -z "$API" ]]; then
  bad "could not read the engine version from core/CMakeLists.txt or core/src/api/api.cpp"
elif [[ "$CM" != "$API" ]]; then
  bad "engine version mismatch: CMake $CM, api.cpp $API"
else
  note "engine version: $CM"
fi

if [[ "$fail" -ne 0 ]]; then
  echo "check_versions: FAILED" >&2
  exit 1
fi
echo "check_versions: OK"

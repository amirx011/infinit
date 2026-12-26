#!/usr/bin/env bash
# Run every automated check: native regression tests, SymPy oracle tests,
# native/oracle cross-checks and Flutter widget tests.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
FLUTTER_BIN="${FLUTTER_BIN:-$HOME/toolchains/flutter-sdk/bin}"

echo "== native build =="
ODE_BUILD_BENCHMARKS=ON "$ROOT/scripts/common/build_core.sh"

echo
echo "== native tests =="
ctest --test-dir "$ROOT/core/build" --output-on-failure

echo
echo "== native benchmarks =="
"$ROOT/scripts/audit/run_benchmarks.sh"

echo
echo "== app version single source =="
"$ROOT/scripts/common/gen_app_version.sh" --check

echo
echo "== audit guards =="
for guard in check_versions check_brand check_license check_i18n check_todos \
             check_sources check_docs check_contract check_artifacts \
             check_packaging check_routes check_study_site check_model_catalog \
             check_knowledge_index; do
  "$ROOT/scripts/audit/$guard.sh"
done

if [[ -n "${INFINIT_FULL_AUDIT:-}" ]]; then
  echo
  echo "== full route flow =="
  "$ROOT/scripts/audit/check_routes.sh" --full
fi

if [[ -n "${INFINIT_FUZZ_SECONDS:-}" ]]; then
  echo
  echo "== sanitizer fuzz ($INFINIT_FUZZ_SECONDS s) =="
  "$ROOT/scripts/audit/fuzz_api.sh" --seconds "$INFINIT_FUZZ_SECONDS"
fi

echo
echo "== SymPy oracle tests =="
(cd "$ROOT/python" && python3 -m pytest -q)

echo
echo "== native ↔ SymPy cross-check =="
python3 "$ROOT/python/tests/compare_cpp.py"

echo
echo "== ODE classification audit =="
python3 "$ROOT/python/bughunt/classify_ode.py"

echo
echo "== LaTeX → expression converter round-trip =="
# The default corpus (39 hand-written expressions plus 300 random trees) is the
# one recorded in the local, git-ignored reports/converter.md; a smaller run
# would overwrite it.
python3 "$ROOT/python/tests/compare_latex.py" --random 300

echo
if [[ -x "$FLUTTER_BIN/flutter" ]]; then
  echo
  echo "== Flutter analysis and widget tests =="
  export PATH="$FLUTTER_BIN:$PATH"
  # Re-resolve the package graph with the selected SDK.  `.dart_tool` is not
  # tracked, so a run under a different Flutter version (or a checkout that
  # moved) would otherwise feed the pinned engine a package_config.json that
  # points at another SDK's framework, and the framework fails to compile.
  (cd "$ROOT/app" && flutter pub get)
  # `test/ux_matrix_test.dart` compares 24 golden screenshots (phone, tablet
  # and desktop; light and dark; home in EN and DE, workbench and settings in
  # EN) and runs inside this suite on Linux, where the goldens were generated.
  #
  # `--no-fatal-infos` is required on Flutter 3.50: `package:flutter/material.dart`
  # is deprecated there and 99 info notices would otherwise fail the suite.
  # Warnings and errors are still fatal, which is the guard AN-002 asked for.
  (cd "$ROOT/app" && flutter analyze --no-pub --no-fatal-infos && flutter test --no-pub)

  # The two harnesses below write into the git-ignored reports/, so they are
  # opt-in: a normal run must not rewrite the reviewed screenshots or the
  # measured numbers.
  if [[ -n "${INFINIT_UX_REPORTS:-}" ]]; then
    echo
    echo "== UI screenshots and performance report =="
    (cd "$ROOT/app" && UX_OUT=after flutter test tool/ux_screenshots_test.dart)
    (cd "$ROOT/app" && flutter test tool/ux_perf_test.dart)
  else
    echo "SKIPPED: UI screenshots and reports. Set INFINIT_UX_REPORTS=1 to"
    echo "         regenerate the git-ignored reports/ux/after/ and reports/ux_perf.md."
  fi
else
  echo "Flutter SDK not found at $FLUTTER_BIN; skipping UI tests."
fi

echo
echo "== verification inventory =="
python3 "$ROOT/scripts/audit/verification_inventory.py"

echo
echo "All checks completed."

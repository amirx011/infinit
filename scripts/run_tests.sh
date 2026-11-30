#!/usr/bin/env bash
# Run every automated check: native regression tests, SymPy oracle tests,
# native/oracle cross-checks and Flutter widget tests.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FLUTTER_BIN="${FLUTTER_BIN:-$HOME/toolchains/flutter-sdk/bin}"

echo "== native build =="
"$ROOT/scripts/build_core.sh"

echo
echo "== native tests =="
ctest --test-dir "$ROOT/core/build" --output-on-failure

echo
echo "== app version single source =="
"$ROOT/scripts/gen_app_version.sh" --check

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
# one reports/converter.md records; a smaller run would overwrite it.
python3 "$ROOT/python/tests/compare_latex.py" --random 300

echo
echo "== formula recognizer =="
if [[ -e "$ROOT/recognizer/third_party/onnxruntime/include/onnxruntime_cxx_api.h" ]]; then
  "$ROOT/scripts/build_recognizer.sh" > /tmp/infinit-recognizer-build.log 2>&1 || {
    cat /tmp/infinit-recognizer-build.log
    exit 1
  }
  MODEL_DIR="${MATHRECOG_MODEL_DIR:-$ROOT/mathrecog_research/models/pix2text-mfr-int8}"
  if [[ -d "$MODEL_DIR" ]]; then
    export MATHRECOG_MODEL_DIR="$MODEL_DIR"
    export MATHRECOG_REQUIRE_MODEL=1
  fi
  (cd "$ROOT/recognizer/build" && ctest --output-on-failure)
else
  echo "SKIPPED: ONNX Runtime is not fetched. Run scripts/fetch_onnxruntime.sh to"
  echo "         build and test libmathrecog. The rest of the suite still runs."
fi

if [[ -x "$FLUTTER_BIN/flutter" ]]; then
  echo
  echo "== Flutter analysis and widget tests =="
  export PATH="$FLUTTER_BIN:$PATH"
  # `test/ux_matrix_test.dart` compares 36 golden screenshots (phone, tablet
  # and desktop; light and dark; EN, FA, AR and DE) and runs inside this suite
  # on Linux, where the goldens were generated.
  (cd "$ROOT/app" && flutter analyze && flutter test)

  # The two harnesses below write into reports/, so they are opt-in: a normal
  # run must not rewrite the reviewed screenshots or the measured numbers.
  if [[ -n "${INFINIT_UX_REPORTS:-}" ]]; then
    echo
    echo "== UI screenshots and performance report =="
    (cd "$ROOT/app" && UX_OUT=after flutter test tool/ux_screenshots_test.dart)
    (cd "$ROOT/app" && flutter test tool/ux_perf_test.dart)
  else
    echo "SKIPPED: UI screenshots and reports. Set INFINIT_UX_REPORTS=1 to"
    echo "         regenerate reports/ux/after/ and reports/ux_perf.md."
  fi
else
  echo "Flutter SDK not found at $FLUTTER_BIN; skipping UI tests."
fi

echo
echo "All checks completed."

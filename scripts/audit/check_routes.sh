#!/usr/bin/env bash
# "Visit and tap everything": the full mode runs the user-flow and UX-matrix
# widget tests.  The default quick mode only proves the harness files exist, so
# the always-on suite stays cheap.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
MODE="${1:-quick}"

for test in app/test/user_flow_test.dart app/test/ux_matrix_test.dart; do
  [[ -f "$ROOT/$test" ]] || { echo "check_routes: missing $test" >&2; exit 1; }
done

if [[ "$MODE" == "--full" || "$MODE" == "full" ]]; then
  FLUTTER_BIN="${FLUTTER_BIN:-$HOME/toolchains/flutter-sdk/bin}"
  [[ -x "$FLUTTER_BIN/flutter" ]] || { echo "check_routes: no Flutter SDK" >&2; exit 2; }
  (cd "$ROOT/app" && PATH="$FLUTTER_BIN:$PATH" flutter test test/user_flow_test.dart test/ux_matrix_test.dart)
fi

echo "check_routes: OK ($MODE)"

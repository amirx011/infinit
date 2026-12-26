#!/usr/bin/env bash
# Run the Google Benchmark target built with -DODE_BUILD_BENCHMARKS=ON.
#
# Usage: scripts/audit/run_benchmarks.sh [--build-dir DIR] [--min-time DURATION]
# Writes reports/bench_core.json (Google Benchmark JSON + env metadata).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/core/build}"
MIN_TIME="0.05s"
while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-dir) BUILD_DIR="$2"; shift 2 ;;
    --min-time) MIN_TIME="$2"; shift 2 ;;
    *) echo "usage: $0 [--build-dir DIR] [--min-time DURATION]" >&2; exit 2 ;;
  esac
done
BIN="$BUILD_DIR/odebench"
if [[ ! -x "$BIN" ]]; then
  echo "run_benchmarks: missing $BIN; configure the build with -DODE_BUILD_BENCHMARKS=ON" >&2
  echo "and INFINIT_BENCHMARK_DIR pointing at Google Benchmark sources" >&2
  exit 2
fi
REPORTS="$ROOT/reports"
mkdir -p "$REPORTS"
RAW="$REPORTS/bench_core.json"
"$BIN" --benchmark_format=json --benchmark_out="$RAW" \
  --benchmark_min_time="$MIN_TIME" --benchmark_repetitions=1
python3 - "$RAW" "$ROOT" <<'PY'
import json
import pathlib
import sys

raw = pathlib.Path(sys.argv[1])
root = pathlib.Path(sys.argv[2])
sys.path.insert(0, str(root / "python" / "audit"))
from report_env import collect_env  # noqa: E402

document = json.loads(raw.read_text(encoding="utf-8"))
document["env"] = collect_env()
raw.write_text(json.dumps(document, indent=2) + "\n", encoding="utf-8")
print(f"wrote reports/bench_core.json ({len(document.get('benchmarks', []))} benchmarks)")
PY

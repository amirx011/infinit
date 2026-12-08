#!/usr/bin/env bash
# Build and run the JSON-ABI fuzz driver under ASan+UBSan.
#
#   scripts/audit/fuzz_api.sh [--seconds N] [--seed S]
#
# The sanitizer build is core/build-asan (clang, -fsanitize=address,undefined).
# Leak detection is off here: phase 6 has a separate 1,000-solve RSS loop, and
# the ODE core intentionally keeps no per-request allocations alive.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="$ROOT/core/build-asan"
OUT="/tmp/infinit-fuzz-api"
SECONDS_ARG=60
SEED_ARG=0x9e3779b97f4a7c15
CALL_TIMEOUT=30
THREADS=1
LAST_FILE=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --seconds) SECONDS_ARG="$2"; shift 2 ;;
    --seed) SEED_ARG="$2"; shift 2 ;;
    --call-timeout) CALL_TIMEOUT="$2"; shift 2 ;;
    --threads) THREADS="$2"; shift 2 ;;
    --last-file) LAST_FILE="$2"; shift 2 ;;
    *) echo "usage: $0 [--seconds N] [--seed S] [--call-timeout N] [--threads N] [--last-file P]" >&2; exit 2 ;;
  esac
done

if [[ ! -f "$BUILD/libodecore.a" ]]; then
  echo "missing $BUILD/libodecore.a; configure core/build-asan with clang and" >&2
  echo "-fsanitize=address,undefined first" >&2
  exit 2
fi

clang++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
  -I"$ROOT/core/include" "$ROOT/core/fuzz/fuzz_api.cpp" \
  "$BUILD/libodecore.a" -o "$OUT"

ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  "$OUT" --seconds "$SECONDS_ARG" --seed "$SEED_ARG" \
    --call-timeout "$CALL_TIMEOUT" --threads "$THREADS" \
    ${LAST_FILE:+--last-file "$LAST_FILE"}

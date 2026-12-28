#!/usr/bin/env bash
# Build and run the JSON-ABI fuzz driver under ASan+UBSan or TSan.
#
#   scripts/audit/fuzz_api.sh [--sanitizer asan|tsan] [--seconds N]
#                             [--seed S] [--threads N]
#
# The default sanitizer build is core/build-asan (clang,
# -fsanitize=address,undefined).  Pass --sanitizer tsan to run the
# multi-threaded driver against core/build-tsan (-fsanitize=thread); the
# scheduler interleaving of concurrent ode_solve calls is only visible there.
# Leak detection is off here: phase 6 has a separate 1,000-solve RSS loop, and
# the ODE core intentionally keeps no per-request allocations alive.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SANITIZER="asan"
BUILD="$ROOT/core/build-asan"
OUT="/tmp/infinit-fuzz-api"
SECONDS_ARG=60
SEED_ARG=0x9e3779b97f4a7c15
CALL_TIMEOUT=30
THREADS=1
LAST_FILE=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --sanitizer) SANITIZER="$2"; shift 2 ;;
    --seconds) SECONDS_ARG="$2"; shift 2 ;;
    --seed) SEED_ARG="$2"; shift 2 ;;
    --call-timeout) CALL_TIMEOUT="$2"; shift 2 ;;
    --threads) THREADS="$2"; shift 2 ;;
    --last-file) LAST_FILE="$2"; shift 2 ;;
    *) echo "usage: $0 [--sanitizer asan|tsan] [--seconds N] [--seed S] [--call-timeout N] [--threads N] [--last-file P]" >&2; exit 2 ;;
  esac
done

SAN_FLAGS=()
RUN_ENV=()
case "$SANITIZER" in
  asan)
    BUILD="$ROOT/core/build-asan"
    SAN_FLAGS=(-fsanitize=address,undefined)
    RUN_ENV=(ASAN_OPTIONS=detect_leaks=0:abort_on_error=1
             UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1)
    ;;
  tsan)
    BUILD="$ROOT/core/build-tsan"
    SAN_FLAGS=(-fsanitize=thread)
    RUN_ENV=(TSAN_OPTIONS=halt_on_error=1:second_deadlock_stack=1)
    # A data race needs at least two concurrent callers.
    if [[ "$THREADS" -lt 2 ]]; then THREADS=2; fi
    ;;
  *)
    echo "unknown sanitizer '$SANITIZER' (expected asan or tsan)" >&2
    exit 2
    ;;
esac

if [[ ! -f "$BUILD/libodecore.a" ]]; then
  echo "missing $BUILD/libodecore.a; configure $BUILD with clang and" >&2
  echo "${SAN_FLAGS[*]} first" >&2
  exit 2
fi

clang++ -std=c++17 -O1 -g "${SAN_FLAGS[@]}" -fno-omit-frame-pointer \
  -I"$ROOT/core/include" "$ROOT/core/fuzz/fuzz_api.cpp" \
  "$BUILD/libodecore.a" -o "$OUT"

# The driver has its own multi-thread watchdog; the outer timeout is a
# belt-and-braces guard so a broken build cannot hold a CI runner indefinitely.
WALL_LIMIT=$((SECONDS_ARG + CALL_TIMEOUT + 30))
env "${RUN_ENV[@]}" \
  timeout --kill-after=5s "${WALL_LIMIT}s" \
    "$OUT" --seconds "$SECONDS_ARG" --seed "$SEED_ARG" \
    --call-timeout "$CALL_TIMEOUT" --threads "$THREADS" \
    ${LAST_FILE:+--last-file "$LAST_FILE"}

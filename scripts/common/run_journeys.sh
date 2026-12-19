#!/usr/bin/env bash
# Run the M1 journey integration tests, collect their screenshots and report
# PASS/FAIL for journeys 1..9.
#
#   scripts/common/run_journeys.sh [linux|android]
#
# linux    runs integration_test/journeys_test.dart on the host; the test writes
#          its screenshots straight into reports/m1/journeys/linux/.
# android  runs the same test on DEVICE (default emulator-5554) and pulls every
#          screenshot the test prints into reports/m1/journeys/android/.
#
# Environment: FLUTTER_BIN, ADB_BIN, DEVICE, JOURNEY_TARGET, JOURNEY_TIMEOUT.
# Exit status: 0 only when the test command succeeds and journeys 1..9 all PASS.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
APP_DIR="$ROOT/app"
REPORT_DIR="$ROOT/reports/m1/journeys"
LINUX_SHOT_DIR="$REPORT_DIR/linux"
ANDROID_SHOT_DIR="$REPORT_DIR/android"
TEST_FILE="integration_test/journeys_test.dart"
PACKAGE_ID="ir.infinit"
JOURNEY_COUNT=9
TIMEOUT_SECS="${JOURNEY_TIMEOUT:-900}"
LIB_PATH="$ROOT/core/build/lib:$ROOT/scanner/third_party/onnxruntime/lib"

die() { printf 'run_journeys: %s\n' "$*" >&2; exit 2; }
warn() { printf 'WARNING: %s\n' "$*" >&2; }

TARGET="${1:-${JOURNEY_TARGET:-linux}}"
case "$TARGET" in
  linux | android) ;;
  *) die "unknown target '$TARGET' (expected 'linux' or 'android')" ;;
esac

resolve_flutter() {
  local candidate
  if [[ -n "${FLUTTER_BIN:-}" ]]; then
    candidate="$FLUTTER_BIN"
    [[ -d "$candidate" ]] && candidate="$candidate/flutter"
    if [[ -x "$candidate" ]]; then
      printf '%s\n' "$candidate"
      return 0
    fi
    warn "FLUTTER_BIN=$FLUTTER_BIN is not executable; trying the defaults" >&2
  fi
  for candidate in /home/RooTx/flutter/bin/flutter \
    "$HOME/toolchains/flutter-sdk/bin/flutter"; do
    if [[ -x "$candidate" ]]; then
      printf '%s\n' "$candidate"
      return 0
    fi
  done
  command -v flutter
}

resolve_adb() {
  if [[ -n "${ADB_BIN:-}" && -x "${ADB_BIN}" ]]; then
    printf '%s\n' "$ADB_BIN"
    return 0
  fi
  if [[ -x /usr/bin/adb ]]; then
    printf '%s\n' /usr/bin/adb
    return 0
  fi
  command -v adb
}

FLUTTER_BIN="$(resolve_flutter)" || die "flutter not found; set FLUTTER_BIN"
[[ -f "$APP_DIR/$TEST_FILE" ]] ||
  die "missing $APP_DIR/$TEST_FILE; nothing to run"

# Run a command in app/ under a 3 GB memory cap, tee every line to $1 and
# return the command's exit status (not tee's).
run_test() {
  local log="$1"
  shift
  local -a prefix=()
  if command -v systemd-run >/dev/null 2>&1 &&
    systemd-run --user --scope -q -p MemoryMax=3G true >/dev/null 2>&1; then
    prefix=(systemd-run --user --scope -q -p MemoryMax=3G)
  else
    warn "systemd-run --user --scope unavailable; running without a memory cap"
  fi
  (cd "$APP_DIR" && "${prefix[@]+"${prefix[@]}"}" "$@") 2>&1 | tee "$log"
  local rc=${PIPESTATUS[0]}
  return "$rc"
}

mkdir -p "$LINUX_SHOT_DIR" "$ANDROID_SHOT_DIR"
rm -f "$LINUX_SHOT_DIR"/j*.png "$ANDROID_SHOT_DIR"/j*.png

cmd=(env "LD_LIBRARY_PATH=$LIB_PATH")
case "$TARGET" in
  linux)
    log="$REPORT_DIR/linux_run.log"
    cmd+=("INFINIT_JOURNEY_SHOT_DIR=$LINUX_SHOT_DIR")
    cmd+=(timeout "$TIMEOUT_SECS" "$FLUTTER_BIN" test --no-pub "$TEST_FILE")
    ;;
  android)
    log="$REPORT_DIR/android_run.log"
    ADB_BIN="$(resolve_adb)" || die "adb not found; set ADB_BIN"
    DEVICE="${DEVICE:-${ANDROID_SERIAL:-emulator-5554}}"
    if ! "$ADB_BIN" devices | awk -v d="$DEVICE" 'NR > 1 && $1 == d && $2 == "device" { found = 1 } END { exit !found }'; then
      die "device '$DEVICE' is not attached (adb devices shows no usable device)"
    fi
    cmd+=(timeout "$TIMEOUT_SECS" "$FLUTTER_BIN" test --no-pub -d "$DEVICE" "$TEST_FILE")
    ;;
esac

printf '== journeys (%s) ==\n' "$TARGET"
printf 'log: %s\n' "$log"
run_test "$log" "${cmd[@]}"
test_status=$?
printf 'test exit status: %s\n' "$test_status"

declare -A STATUS=()
shot_nums=()
shot_paths=()
while IFS= read -r line; do
  line="${line%$'\r'}"
  if [[ $line =~ ^JOURNEY[[:space:]]+([0-9]+)[[:space:]]+SHOT[[:space:]]+(.+)$ ]]; then
    shot_nums+=("${BASH_REMATCH[1]}")
    shot_paths+=("${BASH_REMATCH[2]}")
  elif [[ $line =~ ^JOURNEY[[:space:]]+([0-9]+)[[:space:]]+(PASS|FAIL)([[:space:]].*)?$ ]]; then
    STATUS["${BASH_REMATCH[1]}"]="${BASH_REMATCH[2]}"
  fi
done <"$log"

declare -A SHOT_COUNT=()
for n in "${shot_nums[@]+"${shot_nums[@]}"}"; do
  SHOT_COUNT[$n]=$((${SHOT_COUNT[$n]:-0} + 1))
done

declare -A SUMMARY_SHOT=()
if [[ "$TARGET" == android ]]; then
  declare -A PULLED=()
  declare -A PULL_IDX=()
  for i in "${!shot_paths[@]}"; do
    n="${shot_nums[$i]}"
    p="${shot_paths[$i]}"
    [[ -n "${PULLED[$p]:-}" ]] && continue
    k=$((${PULL_IDX[$n]:-0} + 1))
    PULL_IDX[$n]=$k
    if [[ "${SHOT_COUNT[$n]:-0}" -eq 1 ]]; then
      dest="$ANDROID_SHOT_DIR/j$n.png"
    else
      dest="$ANDROID_SHOT_DIR/j$n-$k.png"
    fi
    tmp="$dest.part"
    if ! "$ADB_BIN" -s "$DEVICE" exec-out run-as "$PACKAGE_ID" cat "$p" >"$tmp" 2>>"$log"; then
      rm -f "$tmp"
      warn "adb pull failed for journey $n: $p"
      continue
    fi
    magic="$(head -c 8 "$tmp" | od -An -tx1 | tr -d ' \n')"
    if [[ -s "$tmp" && "$magic" == "89504e470d0a1a0a" ]]; then
      mv -f "$tmp" "$dest"
      PULLED[$p]="$dest"
      SUMMARY_SHOT[$n]="$dest"
    else
      rm -f "$tmp"
      warn "not a PNG (${magic:-empty}) for journey $n: $p"
    fi
  done
else
  for i in "${!shot_paths[@]}"; do
    n="${shot_nums[$i]}"
    p="${shot_paths[$i]}"
    if [[ -f "$p" ]]; then
      SUMMARY_SHOT[$n]="$p"
    else
      warn "screenshot not found for journey $n: $p"
    fi
  done
fi

overall=0
printf '\n== summary ==\n'
for n in $(seq 1 "$JOURNEY_COUNT"); do
  st="${STATUS[$n]:-}"
  if [[ "$st" != "PASS" ]]; then
    overall=1
    [[ -z "$st" ]] && st="FAIL (no result line)"
  fi
  if [[ -n "${SUMMARY_SHOT[$n]:-}" ]]; then
    printf 'JOURNEY %s %s [shot: %s]\n' "$n" "$st" "${SUMMARY_SHOT[$n]}"
  else
    printf 'JOURNEY %s %s\n' "$n" "$st"
  fi
done

if [[ "$test_status" -ne 0 ]]; then
  overall=1
  printf '\ntest command failed (exit %s); see %s\n' "$test_status" "$log"
fi
if [[ "$overall" -ne 0 ]]; then
  printf 'RESULT: FAIL\n'
  exit 1
fi
printf 'RESULT: PASS (journeys 1..%s)\n' "$JOURNEY_COUNT"
exit 0

#!/usr/bin/env bash
# Guard: a release bundle must ship the Architecture 2 kernel.
#
# The general calculator lives in core/calc_kernel and is linked into
# libodecore.so.  A bundle built from a stale engine, or a packaging step that
# copies the wrong library, would silently lose calc_kernel_eval_json.  This
# check inspects the C ABI symbols in the core library and, when a Linux
# bundle exists, in the library next to the shipped runner.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

fail=0
note() { printf '  %s\n' "$*"; }
bad() { printf '  FAIL: %s\n' "$*" >&2; fail=1; }

has_kernel_abi() {
  local lib="$1" sym syms
  syms="$(nm -D --defined-only "$lib" 2>/dev/null || true)"
  for sym in calc_kernel_eval_json calc_kernel_free_string calc_kernel_version; do
    grep -q " ${sym}\$" <<<"$syms" || return 1
  done
  return 0
}

echo "1. core shared library exports the kernel C ABI"
CORE_LIB="core/build/lib/libodecore.so"
if [[ ! -e "$CORE_LIB" ]]; then
  note "skipped (build the core first)"
elif has_kernel_abi "$CORE_LIB"; then
  note "$CORE_LIB"
else
  bad "$CORE_LIB does not export calc_kernel_*; a stale library is linked"
fi

echo "2. Linux release bundle ships the same ABI"
BUNDLE="app/build/linux/x64/release/bundle"
BUNDLE_LIB="$BUNDLE/lib/libodecore.so.0"
if [[ ! -d "$BUNDLE" ]]; then
  note "skipped (no release bundle in app/build)"
else
  [[ -x "$BUNDLE/infinit" ]] || bad "$BUNDLE/infinit is missing"
  if [[ ! -f "$BUNDLE_LIB" ]]; then
    bad "$BUNDLE_LIB is missing"
  elif has_kernel_abi "$BUNDLE_LIB"; then
    note "$BUNDLE_LIB"
  else
    bad "$BUNDLE_LIB does not export calc_kernel_*"
  fi
  if [[ -x "$BUNDLE/infinit" ]]; then
    missing="$(ldd "$BUNDLE/infinit" 2>/dev/null | awk '/not found/ {print $1}')"
    if [[ -n "$missing" ]]; then
      bad "the runner cannot resolve: $missing"
    else
      note "runner dependencies resolve"
    fi
  fi
fi

if [[ "$fail" -ne 0 ]]; then
  echo "check_packaging: FAILED" >&2
  exit 1
fi
echo "check_packaging: OK"

#!/usr/bin/env bash
# Build the Linux desktop bundle.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLCHAINS="${TOOLCHAINS:-$HOME/toolchains}"
FLUTTER_BIN="${FLUTTER_BIN:-$TOOLCHAINS/flutter-sdk/bin}"
MODE="${MODE:-release}"

# 1. Native engine
"$ROOT/scripts/build_core.sh"

# 2. GTK development files.
#    Fedora ships the GTK runtime without the -devel packages, so the local flow
#    builds a private sysroot.  Debian, Ubuntu and the CI runner install
#    libgtk-3-dev instead, and the system pkg-config already knows about it.
PKG_CONFIG="${PKG_CONFIG:-}"
if [[ -z "$PKG_CONFIG" ]]; then
  if [[ -x "$TOOLCHAINS/bin/pkg-config" ]]; then
    PKG_CONFIG="$TOOLCHAINS/bin/pkg-config"
  else
    PKG_CONFIG="pkg-config"
  fi
fi
if ! "$PKG_CONFIG" --exists gtk+-3.0 2>/dev/null; then
  "$ROOT/scripts/setup_gtk_sysroot.sh"
  PKG_CONFIG="$TOOLCHAINS/bin/pkg-config"
fi

export PATH="$TOOLCHAINS/bin:$FLUTTER_BIN:$PATH"
export PKG_CONFIG
export GTK_SYSROOT="${GTK_SYSROOT:-$TOOLCHAINS/gtk-sysroot}"

cd "$ROOT/app"
if ! flutter pub get --offline; then
  echo "Offline pub get failed; retrying online..." >&2
  flutter pub get
fi
flutter build linux "--$MODE" --no-pub

BUNDLE="$ROOT/app/build/linux/x64/$MODE/bundle"

# The neural recognizer and its ONNX Runtime are separate libraries so the ODE
# core never links them.  Both the model and the libraries used to be
# developer-machine only, which left the released bundle unable to scan.
if [[ ! -e "$ROOT/recognizer/third_party/onnxruntime/lib/libonnxruntime.so" ]]; then
  "$ROOT/scripts/fetch_onnxruntime.sh"
fi
"$ROOT/scripts/build_recognizer.sh"
mkdir -p "$BUNDLE/lib"
cp -L "$(readlink -f "$ROOT/recognizer/build/libmathrecog.so")" \
  "$BUNDLE/lib/libmathrecog.so"
# The SONAMEs are versioned (libonnxruntime.so.1, libodecore.so.0) and the
# app also opens the unversioned names, so both have to be present.  Symlinks
# keep the bundle one copy of each; tar and the AppImage preserve them.
ORT_LIB="$(readlink -f "$ROOT/recognizer/third_party/onnxruntime/lib/libonnxruntime.so")"
cp -L "$ORT_LIB" "$BUNDLE/lib/libonnxruntime.so.1"
ln -sf libonnxruntime.so.1 "$BUNDLE/lib/libonnxruntime.so"
cp -L "$(readlink -f "$ROOT/core/build/lib/libodecore.so")" \
  "$BUNDLE/lib/libodecore.so.0"
ln -sf libodecore.so.0 "$BUNDLE/lib/libodecore.so"

if ldd "$BUNDLE/lib/libmathrecog.so" | grep -q 'not found'; then
  echo "libmathrecog has unresolved libraries:" >&2
  ldd "$BUNDLE/lib/libmathrecog.so" >&2
  exit 1
fi
if ! readelf -d "$BUNDLE/lib/libmathrecog.so" | grep -q '\$ORIGIN'; then
  echo "libmathrecog has no \$ORIGIN rpath; it will not find its libraries" >&2
  exit 1
fi
for needed in libonnxruntime.so.1 libodecore.so.0; do
  if [[ ! -e "$BUNDLE/lib/$needed" ]]; then
    echo "the bundle is missing $needed" >&2
    exit 1
  fi
done

# Ship the tiny Julia bridge source next to the executable.  The Julia runtime
# itself is never bundled: if `julia` is not installed the app silently uses the
# C++ core.
mkdir -p "$BUNDLE/julia/src"
cp "$ROOT/julia/Project.toml" "$BUNDLE/julia/"
cp "$ROOT/julia/src/"*.jl "$BUNDLE/julia/src/"

echo
echo "Bundle: $BUNDLE"
echo "Run:    $BUNDLE/infinit"

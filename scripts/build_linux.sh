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

# libodecore links the classical scanner against OpenCV. Release bundles turn
# the camera components off and carry OpenCV core+imgproc plus their non-base
# runtime dependencies, because distro SONAMEs differ (Fedora ships .413,
# Ubuntu 22.04 .4.5d) and linking one distro's copy makes the engine unloadable
# on every other one.
mkdir -p "$BUNDLE/lib"
cp -L "$(readlink -f "$ROOT/core/build/lib/libodecore.so")" \
  "$BUNDLE/lib/libodecore.so.0"
ln -sf libodecore.so.0 "$BUNDLE/lib/libodecore.so"

copy_runtime() {
  local library="$1" dep base
  ldd "$library" 2>/dev/null | while read -r line; do
    dep="$(printf '%s\n' "$line" | sed -n 's/.*=> \(\/[^ ]*\).*/\1/p')"
    [[ -n "$dep" ]] || continue
    base="$(basename "$dep")"
    case "$base" in
      ld-linux*|libc.so*|libm.so*|libpthread*|libdl.so*|librt.so*|\
      libgcc_s.so*|libstdc++.so*|libresolv.so*|libutil.so*|libnsl.so*)
        continue ;;
    esac
    [[ -e "$BUNDLE/lib/$base" ]] && continue
    cp -L "$dep" "$BUNDLE/lib/$base"
  done
}

# Three passes follow libodecore -> OpenCV -> OpenCV's own dependencies.
for _ in 1 2 3; do
  for library in "$BUNDLE/lib/"*.so*; do
    copy_runtime "$library"
  done
done

if ldd "$BUNDLE/lib/libodecore.so.0" | grep -q 'not found'; then
  echo "libodecore has unresolved libraries:" >&2
  ldd "$BUNDLE/lib/libodecore.so.0" >&2
  exit 1
fi
if ! readelf -d "$BUNDLE/lib/libodecore.so.0" | grep -q '\$ORIGIN'; then
  echo "libodecore has no \$ORIGIN rpath; it will not find its libraries" >&2
  exit 1
fi
for needed in libodecore.so.0 libodecore.so; do
  if [[ ! -e "$BUNDLE/lib/$needed" ]]; then
    echo "the bundle is missing $needed" >&2
    exit 1
  fi
done
if ! nm -D "$BUNDLE/lib/libodecore.so.0" | grep -q ' T scanner_read'; then
  echo "the bundle has no classical scanner (is libopencv-dev installed?)" >&2
  exit 1
fi

# Ship the tiny Julia bridge source next to the executable.  The Julia runtime
# itself is never bundled: if `julia` is not installed the app silently uses the
# C++ core.
mkdir -p "$BUNDLE/julia/src"
cp "$ROOT/julia/Project.toml" "$BUNDLE/julia/"
cp "$ROOT/julia/src/"*.jl "$BUNDLE/julia/src/"

echo
echo "Bundle: $BUNDLE"
echo "Run:    $BUNDLE/infinit"

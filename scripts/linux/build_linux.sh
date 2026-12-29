#!/usr/bin/env bash
# Build the Linux desktop bundle.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TOOLCHAINS="${TOOLCHAINS:-$HOME/toolchains}"
FLUTTER_BIN="${FLUTTER_BIN:-$TOOLCHAINS/flutter-sdk/bin}"
MODE="${MODE:-release}"

# The Linux bundle ships the scanner without the desktop camera. videoio and
# imgcodecs pull FFmpeg/GStreamer and distro-specific image libraries into the
# bundle, which is exactly how a release ends up needing an Ubuntu-only
# libjpeg.so.8 on Fedora.
export ODE_SCANNER_VIDEO="${ODE_SCANNER_VIDEO:-OFF}"
# The recognizer is the only reader; keep the native build in sync with the
# Dart defines below.
export INFINIT_RECOGNIZER="${INFINIT_RECOGNIZER:-1}"

# 1. Native engine.  The recognizer is the only scanner now, so the desktop
#    bundle builds it in by default.  INFINIT_RECOGNIZER=0 gives an engine
#    without a reader, which is only useful for CI that exercises the rest of
#    the app.
if [[ "$INFINIT_RECOGNIZER" == 1 ]]; then
  "$ROOT/scripts/common/fetch_onnxruntime.sh"
  INFINIT_RECOGNIZER=1 "$ROOT/scripts/common/stage_scanner_model.sh"
else
  INFINIT_RECOGNIZER=0 "$ROOT/scripts/common/stage_scanner_model.sh"
fi
"$ROOT/scripts/common/build_core.sh"

# The optional math reasoning runtime is independent of libodecore and opened
# through FFI.  Build it separately so INFINIT_ASSISTANT=0 still produces a
# bundle without it, and the app degrades to its unavailable state.
ASSISTANT="${INFINIT_ASSISTANT:-1}"
case "$ASSISTANT" in
  0|OFF|false) ASSISTANT=0 ;;
  *) ASSISTANT=1 ;;
esac
if [[ "$ASSISTANT" == 1 ]]; then
  cmake -S "$ROOT/assistant" -B "$ROOT/assistant/build-linux" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DINFINIT_ASSISTANT=ON \
    -DINFINIT_LLM_BUILD_TESTS=OFF \
    -DINFINIT_LLM_VULKAN="${INFINIT_LLM_VULKAN:-OFF}"
  cmake --build "$ROOT/assistant/build-linux" -j "${JOBS:-$(nproc)}"
fi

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
  "$ROOT/scripts/linux/setup_gtk_sysroot.sh"
  PKG_CONFIG="$TOOLCHAINS/bin/pkg-config"
fi

export PATH="$TOOLCHAINS/bin:$FLUTTER_BIN:$PATH"
export PKG_CONFIG
export GTK_SYSROOT="${GTK_SYSROOT:-$TOOLCHAINS/gtk-sysroot}"

cd "$ROOT/app"
if ! flutter pub get --offline; then
  echo "Offline pub get failed; refusing to fetch packages from the network." >&2
  exit 1
fi
dart_defines=()
if [[ "$INFINIT_RECOGNIZER" == 1 ]]; then
  dart_defines+=("--dart-define=INFINIT_NEURAL_SCANNER=true")
  if [[ "${INFINIT_NEURAL_REVIEW:-0}" == 1 ]]; then
    dart_defines+=("--dart-define=INFINIT_NEURAL_REVIEW=true")
  fi
fi
if (( ${#dart_defines[@]} )); then
  flutter build linux --no-pub "--$MODE" "${dart_defines[@]}"
else
  flutter build linux --no-pub "--$MODE"
fi

BUNDLE="$ROOT/app/build/linux/x64/$MODE/bundle"

# libodecore links OpenCV only when ODE_SCANNER_VIDEO builds the desktop
# camera; release bundles turn it off.  When it is on, its runtime dependencies
# travel with the bundle, because distro SONAMEs differ (Fedora ships .413,
# Ubuntu 22.04 .4.5d) and linking one distro's copy makes the engine unloadable
# on every other one.
mkdir -p "$BUNDLE/lib"
cp -L "$(readlink -f "$ROOT/core/build/lib/libodecore.so")" \
  "$BUNDLE/lib/libodecore.so.0"
ln -sf libodecore.so.0 "$BUNDLE/lib/libodecore.so"

# Legal texts travel with every Linux bundle: the packaging scripts add these
# to /usr/share/... but the raw tar.gz layout also carries them at its root.
cp "$ROOT/LICENSE" "$ROOT/NOTICE" "$ROOT/THIRD_PARTY_NOTICES.md" "$BUNDLE/"
rm -rf "$BUNDLE/licenses"
cp -a "$ROOT/docs/compliance/licenses" "$BUNDLE/licenses"

# libodecore needs `libonnxruntime.so.1` when the recognizer is compiled in.
# It is not on the host search path (only the build's $ORIGIN rpath finds it),
# so ldd below cannot discover it and the bundle would miss its runtime.
if [[ "$INFINIT_RECOGNIZER" == 1 ]]; then
  ort_lib="$ROOT/scanner/third_party/onnxruntime/lib"
  if [[ ! -e "$ort_lib/libonnxruntime.so" ]]; then
    echo "ONNX Runtime library missing from $ort_lib" >&2
    echo "Run scripts/common/fetch_onnxruntime.sh or point ONNXRUNTIME_ROOT at it." >&2
    exit 1
  fi
  ort_real="$(readlink -f "$ort_lib/libonnxruntime.so")"
  cp -L "$ort_real" "$BUNDLE/lib/$(basename "$ort_real")"
  ln -sf "$(basename "$ort_real")" "$BUNDLE/lib/libonnxruntime.so.1"
  ln -sf libonnxruntime.so.1 "$BUNDLE/lib/libonnxruntime.so"
  if [[ ! -f "$BUNDLE/lib/libonnxruntime.so.1" ]]; then
    echo "the bundle is missing libonnxruntime.so.1 beside libodecore" >&2
    exit 1
  fi
fi

clean_ldd() {
  env -u INFINIT_LLM_LIB LD_LIBRARY_PATH="" ldd "$@"
}

# FlexiBLAS loads its backend plugins from <dir of libflexiblas>/flexiblas,
# relative to the wrapper itself. Resolve that directory from the freshly
# built engine, which still points at the host copy instead of the bundle.
FLEXIBLAS_BACKENDS=""
flexiblas_host="$(ldd "$ROOT/core/build/lib/libodecore.so" 2>/dev/null \
  | awk '/libflexiblas\.so/ {print $3; exit}')"
if [[ -n "$flexiblas_host" ]]; then
  FLEXIBLAS_BACKENDS="$(dirname "$(readlink -f "$flexiblas_host")")/flexiblas"
fi

# Follow only the dependencies of libodecore, not every library in the
# Flutter bundle. Seeding this from the whole lib/ directory would copy the
# runner's GTK stack from the build machine into the bundle, and those Ubuntu
# libraries pull Ubuntu-only sonames such as libjpeg.so.8 and libpcre.so.3
# that do not exist on Fedora.
copy_runtime_deps() {
  local library dep base target
  local queue=("$1")
  while (( ${#queue[@]} )); do
    library="${queue[0]}"
    queue=("${queue[@]:1}")
    while read -r line; do
      dep="$(printf '%s\n' "$line" | sed -n 's/.*=> \(\/[^ ]*\).*/\1/p')"
      [[ -n "$dep" ]] || continue
      base="$(basename "$dep")"
      case "$base" in
        ld-linux*|libc.so*|libm.so*|libpthread*|libdl.so*|librt.so*|\
        libgcc_s.so*|libstdc++.so*|libresolv.so*|libutil.so*|libnsl.so*|\
        libz.so*|libzstd.so*|liblzma.so*|libbz2.so*)
          continue ;;
      esac
      target="$BUNDLE/lib/$base"
      [[ -e "$target" ]] && continue
      cp -L "$dep" "$target"
      queue+=("$target")
    done < <(clean_ldd "$library" 2>/dev/null)
  done
}

copy_runtime_deps "$BUNDLE/lib/libodecore.so.0"

if [[ "$ASSISTANT" == 1 ]]; then
  ASST_LIB="$ROOT/assistant/build-linux/libinfinit_llm.so"
  if [[ ! -e "$ASST_LIB" ]]; then
    echo "the assistant runtime was requested but $ASST_LIB is missing" >&2
    exit 1
  fi
  cp -L "$ASST_LIB" "$BUNDLE/lib/libinfinit_llm.so"
  copy_runtime_deps "$BUNDLE/lib/libinfinit_llm.so"
  if ! readelf -d "$BUNDLE/lib/libinfinit_llm.so" | grep '\$ORIGIN' > /dev/null; then
    echo "libinfinit_llm has no \$ORIGIN rpath; it will not find its libraries" >&2
    exit 1
  fi
  if clean_ldd "$BUNDLE/lib/libinfinit_llm.so" | grep 'not found' > /dev/null; then
    echo "libinfinit_llm has unresolved libraries:" >&2
    clean_ldd "$BUNDLE/lib/libinfinit_llm.so" >&2
    exit 1
  fi
  if ! nm -D "$BUNDLE/lib/libinfinit_llm.so" | grep ' T infinit_llm_create' > /dev/null; then
    echo "libinfinit_llm.so does not export infinit_llm_create" >&2
    exit 1
  fi
fi

# The flexiblas wrapper is useless without its plugins: the first BLAS call
# aborts with "Failed to load the BLAS fallback library" when the wrapper sits
# alone in the bundle. The fallback LAPACK and netlib backends are
# self-contained, so they cover a host whose /etc/flexiblasrc names a backend
# we did not ship (for example openblas).
if [[ -e "$BUNDLE/lib/libflexiblas.so.3" ]]; then
  if [[ -z "$FLEXIBLAS_BACKENDS" || ! -d "$FLEXIBLAS_BACKENDS" ]]; then
    echo "libflexiblas was bundled without a backend directory." >&2
    exit 1
  fi
  mkdir -p "$BUNDLE/lib/flexiblas"
  copied_backend=0
  for backend in libflexiblas_fallback_lapack.so libflexiblas_netlib.so; do
    if [[ -e "$FLEXIBLAS_BACKENDS/$backend" ]]; then
      cp -L "$FLEXIBLAS_BACKENDS/$backend" "$BUNDLE/lib/flexiblas/$backend"
      copied_backend=1
    fi
  done
  if (( ! copied_backend )); then
    echo "no usable flexiblas backend found in $FLEXIBLAS_BACKENDS" >&2
    exit 1
  fi
fi

# The Flutter runner and any OpenCV camera libraries must keep using the distro
# GTK and image stack. Catching a bundled system library here prevents the
# Ubuntu-only soname failure from reaching a release.
for forbidden in libgtk-3.so* libglib-2.0.so* libgdk-3.so* \
                 libgdk_pixbuf-2.0.so* libjpeg.so* libpng*.so* \
                 libpcre*.so* libfontconfig.so* libfreetype.so* \
                 libharfbuzz.so* libcairo.so*; do
  for match in "$BUNDLE/lib/"$forbidden; do
    if [[ -e "$match" ]]; then
      echo "the bundle must not carry a system library: $(basename "$match")" >&2
      exit 1
    fi
  done
done

# grep without -q on purpose: -q exits at the first match, the producer then
# dies of SIGPIPE, and `set -o pipefail` reports the whole check as failed.
if clean_ldd "$BUNDLE/infinit" | grep 'not found' > /dev/null; then
  echo "the app has unresolved libraries:" >&2
  clean_ldd "$BUNDLE/infinit" >&2
  exit 1
fi
if clean_ldd "$BUNDLE/lib/libodecore.so" | grep 'not found' > /dev/null; then
  echo "libodecore has unresolved libraries:" >&2
  clean_ldd "$BUNDLE/lib/libodecore.so" >&2
  exit 1
fi
if ! readelf -d "$BUNDLE/lib/libodecore.so" | grep '\$ORIGIN' > /dev/null; then
  echo "libodecore has no \$ORIGIN rpath; it will not find its libraries" >&2
  exit 1
fi
for needed in libodecore.so.0 libodecore.so libonnxruntime.so.1; do
  if [[ "$needed" == libonnxruntime.so.1 && "$INFINIT_RECOGNIZER" != 1 ]]; then
    continue
  fi
  if [[ ! -e "$BUNDLE/lib/$needed" ]]; then
    echo "the bundle is missing $needed" >&2
    exit 1
  fi
done
if ! nm -D "$BUNDLE/lib/libodecore.so.0" | grep ' T scanner_read' > /dev/null; then
  echo "the bundle has no scanner" >&2
  exit 1
fi

# Flutter copies the plugin .so files out of the CMake build tree, so a plugin
# built against the private GTK sysroot keeps that build path as its RUNPATH.
# The path is meaningless on a reader's machine and rpmbuild's check-rpaths
# rejects it, so point every plugin at its own directory when patchelf is
# available.  Local machines without patchelf can still package an RPM:
# scripts/linux/package_rpm.sh tells rpmbuild to ignore this one check.
if command -v patchelf > /dev/null 2>&1; then
  while IFS= read -r so; do
    # `grep` exits 1 when the object simply has no RPATH/RUNPATH, which is
    # common for the Flutter plugins.  With pipefail that would end the whole
    # build, so treat "no runpath" as an empty value.
    runpath="$(readelf -d "$so" 2>/dev/null \
      | grep -E '\((RPATH|RUNPATH)\)' \
      | sed -n 's/^.*\[\(.*\)\]$/\1/p' || true)"
    case "$runpath" in
      *"$ROOT"*|*/home/*|*/build/*)
        patchelf --set-rpath '$ORIGIN' "$so"
        echo "normalised RUNPATH: $(basename "$so")"
        ;;
    esac
  done < <(find "$BUNDLE" -name '*.so*' -type f)
fi

echo
echo "Bundle: $BUNDLE"
echo "Run:    $BUNDLE/infinit"

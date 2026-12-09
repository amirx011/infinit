#!/usr/bin/env bash
# Build libodecore.so for the Android ABIs and (optionally) package the APK.
#
#   scripts/build_android.sh              # native engine + APK
#   scripts/build_android.sh --core-only  # native engine only (used by Gradle)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ANDROID_SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/Android/Sdk}}"
FLUTTER_BIN="${FLUTTER_BIN:-$HOME/toolchains/flutter-sdk/bin}"

CORE_ONLY=0
ARGS=()
for arg in "$@"; do
  case "$arg" in
    --core-only) CORE_ONLY=1 ;;
    -h|--help)
      sed -n '2,5p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
    *) ARGS+=("$arg") ;;
  esac
done
if (( ${#ARGS[@]} )); then set -- "${ARGS[@]}"; else set --; fi

if [[ -n "${ANDROID_NDK_HOME:-}" ]]; then
  NDK="$ANDROID_NDK_HOME"
elif [[ -n "${ANDROID_NDK_ROOT:-}" ]]; then
  NDK="$ANDROID_NDK_ROOT"
else
  NDK="$(ls -d "$ANDROID_SDK"/ndk/* 2>/dev/null | sort -V | tail -1 || true)"
fi

if [[ -z "${NDK:-}" || ! -f "$NDK/build/cmake/android.toolchain.cmake" ]]; then
  cat >&2 <<EOF
Android NDK not found.
Install one with:
  $ANDROID_SDK/cmdline-tools/bin/sdkmanager --sdk_root=$ANDROID_SDK "ndk;29.0.14206865"
or set ANDROID_NDK_HOME to an existing NDK.
EOF
  exit 1
fi

if ! command -v cmake >/dev/null 2>&1 || ! command -v ninja >/dev/null 2>&1; then
  echo "cmake and ninja are required to cross-compile the native engine." >&2
  exit 1
fi

echo "Using NDK: $NDK"

# opencv-mobile 4.14 references libomp symbols (`__kmpc_dispatch_deinit`) that
# only NDK 29 (clang 21) exports; NDK 27 fails at link time. The release
# workflow pins 29, and this note saves the next person the same hunt.

OPENCV_MOBILE="$ROOT/third_party/opencv-mobile/sdk/native/jni"
if [[ ! -f "$OPENCV_MOBILE/OpenCVConfig.cmake" ]]; then
  echo "OpenCV mobile not found; fetching it..."
  "$ROOT/scripts/fetch_opencv_mobile.sh"
fi

ABIS=(${ABIS:-arm64-v8a armeabi-v7a x86_64})
API="${ANDROID_API:-21}"

# The formula recognizer is the default build.  Size is not capped: a universal
# APK carries one ONNX Runtime per ABI and that is accepted.  Set
# INFINIT_RECOGNIZER=0 for the smaller classical reader.
RECOGNIZER="${INFINIT_RECOGNIZER:-1}"
# Gradle re-enters build_android.sh --core-only without our shell variables, so
# the switch has to be exported or the native engine and the Dart defines drift.
export INFINIT_RECOGNIZER="$RECOGNIZER"
ORT_ROOT="$ROOT/scanner/third_party/onnxruntime"
if [[ "$RECOGNIZER" == 1 ]]; then
  "$ROOT/scripts/fetch_onnxruntime_android.sh"
  INFINIT_RECOGNIZER=1 "$ROOT/scripts/stage_scanner_model.sh"
else
  INFINIT_RECOGNIZER=0 "$ROOT/scripts/stage_scanner_model.sh"
fi

# Flutter packages every directory under jniLibs, not only the ABIs in
# --target-platform.  A previous multi-ABI build would otherwise leave a runtime
# for one ABI and a stale engine for another in the same APK.
if [[ -d "$ROOT/app/android/app/src/main/jniLibs" ]]; then
  for stale in "$ROOT/app/android/app/src/main/jniLibs"/*; do
    [[ -d "$stale" ]] || continue
    keep=0
    for abi in "${ABIS[@]}"; do
      [[ "$(basename "$stale")" == "$abi" ]] && keep=1
    done
    (( keep )) || rm -rf "$stale"
  done
fi

for abi in "${ABIS[@]}"; do
  echo
  echo "== building libodecore.so for $abi =="
  build="$ROOT/core/build-android/$abi"
  ort_args=()
  if [[ "$RECOGNIZER" == 1 ]]; then
    ort_args+=(-DODE_SCANNER_ONNX=ON
               -DONNXRUNTIME_INCLUDE_DIR="$ORT_ROOT/include"
               -DONNXRUNTIME_LIBRARY="$ORT_ROOT/android/$abi/libonnxruntime.so")
  else
    # Explicit OFF: the build directory caches ONNXRUNTIME_* from an earlier
    # recognizer build, and CMake would otherwise keep linking the engine.
    ort_args+=(-DODE_SCANNER_ONNX=OFF)
  fi
  cmake -S "$ROOT/core" -B "$build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" \
    -DANDROID_PLATFORM="android-$API" \
    -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=Release \
    -DOpenCV_DIR="$OPENCV_MOBILE" \
    -DODE_BUILD_TESTS=OFF \
    -DODE_BUILD_STATIC=OFF \
    "${ort_args[@]}"
  cmake --build "$build" -j "${JOBS:-$(nproc)}"

  dest="$ROOT/app/android/app/src/main/jniLibs/$abi"
  mkdir -p "$dest"
  cp "$build/lib/libodecore.so" "$dest/libodecore.so"
  if [[ "$RECOGNIZER" == 1 ]]; then
    cp "$ORT_ROOT/android/$abi/libonnxruntime.so" "$dest/libonnxruntime.so"
  else
    rm -f "$dest/libonnxruntime.so"
  fi
  # OpenCV's static archives carry debug info. Strip locals but keep the
  # dynamic scanner/ODE exports the FFI bridge needs.
  STRIP="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip"
  if [[ -x "$STRIP" ]]; then
    "$STRIP" --strip-unneeded "$dest/libodecore.so"
  fi
  echo "  -> $dest/libodecore.so"

done

if [[ "$CORE_ONLY" == 1 ]]; then
  echo
  echo "Native engine staged for: ${ABIS[*]}"
  echo "Location: $ROOT/app/android/app/src/main/jniLibs"
  exit 0
fi

# Flutter/Gradle occasionally insists on a specific NDK revision.  Point it at
# the installed one so a clean machine does not try to download another copy.
NDK_VERSION="$(basename "$NDK")"
export INFINIT_NDK_VERSION="$NDK_VERSION"

export PATH="$FLUTTER_BIN:$PATH"
cd "$ROOT/app"
if ! flutter pub get --offline; then
  echo "Offline pub get failed; retrying online..." >&2
  flutter pub get
fi

dart_defines=()
if [[ "$RECOGNIZER" == 1 ]]; then
  dart_defines+=("--dart-define=INFINIT_NEURAL_SCANNER=true")
  if [[ "${INFINIT_NEURAL_REVIEW:-0}" == 1 ]]; then
    dart_defines+=("--dart-define=INFINIT_NEURAL_REVIEW=true")
  fi
fi

flutter build apk --release --target-platform android-arm64,android-arm,android-x64 \
  --no-pub "${dart_defines[@]}" "$@"

VERSION="$(sed -n 's/^version: \([^+]*\).*/\1/p' "$ROOT/app/pubspec.yaml")"
APK="$ROOT/app/build/app/outputs/flutter-apk/app-release.apk"
echo
echo "APK: $APK"
if [[ -f "$APK" ]]; then
  mkdir -p "$ROOT/release"
  cp "$APK" "$ROOT/release/infinit-lab-$VERSION-android.apk"
  echo "Release APK: $ROOT/release/infinit-lab-$VERSION-android.apk"
  "$ROOT/scripts/verify_apk_signature.sh" "$ROOT/release/infinit-lab-$VERSION-android.apk"
fi

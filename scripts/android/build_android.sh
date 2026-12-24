#!/usr/bin/env bash
# Build libodecore.so for the Android ABIs and (optionally) package the APK.
#
#   scripts/android/build_android.sh              # native engine + APK
#   scripts/android/build_android.sh --core-only  # native engine only (used by Gradle)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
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

# 64-bit ABIs only.  The discrete-mathematics workbenches compute in __int128,
# and clang cannot compile that for 32-bit ARM, so armeabi-v7a does not build
# from this tree at all.  The guard below turns an explicit 32-bit request into
# a clear error instead of a failed compile in the middle of the ABI loop.
ABIS=(${ABIS:-arm64-v8a x86_64})
API="${ANDROID_API:-21}"
# llama.cpp uses posix_madvise(), which bionic only exposes from API 23; the
# app's minSdk is 24, so the assistant library targets that while the core
# keeps its historical API 21 baseline.
ASSISTANT_API="${INFINIT_ASSISTANT_API:-24}"

for abi in "${ABIS[@]}"; do
  if [[ "$abi" == "armeabi-v7a" ]]; then
    echo "armeabi-v7a is no longer supported: the exact engine uses __int128," >&2
    echo "which 32-bit ARM cannot build. Use arm64-v8a and x86_64." >&2
    exit 2
  fi
done

# The formula recognizer is the default build and the only reader.  Size is not
# capped: a universal APK carries one ONNX Runtime per ABI and that is accepted.
# Set INFINIT_RECOGNIZER=0 for an engine without a scanner.
RECOGNIZER="${INFINIT_RECOGNIZER:-1}"
# Gradle re-enters build_android.sh --core-only without our shell variables, so
# the switch has to be exported or the native engine and the Dart defines drift.
export INFINIT_RECOGNIZER="$RECOGNIZER"
ASSISTANT="${INFINIT_ASSISTANT:-1}"
case "$ASSISTANT" in
  0|OFF|false) ASSISTANT=0 ;;
  *) ASSISTANT=1 ;;
esac
export INFINIT_ASSISTANT="$ASSISTANT"
ORT_ROOT="$ROOT/scanner/third_party/onnxruntime"
if [[ "$RECOGNIZER" == 1 ]]; then
  "$ROOT/scripts/android/fetch_onnxruntime_android.sh"
  INFINIT_RECOGNIZER=1 "$ROOT/scripts/common/stage_scanner_model.sh"
else
  INFINIT_RECOGNIZER=0 "$ROOT/scripts/common/stage_scanner_model.sh"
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
  # Strip locals but keep the dynamic scanner/ODE exports the FFI bridge needs.
  STRIP="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip"
  if [[ -x "$STRIP" ]]; then
    "$STRIP" --strip-unneeded "$dest/libodecore.so"
  fi
  echo "  -> $dest/libodecore.so"

  if [[ "$ASSISTANT" == 1 ]]; then
    echo "== building libinfinit_llm.so for $abi =="
    abuild="$ROOT/assistant/build-android/$abi"
    cmake -S "$ROOT/assistant" -B "$abuild" -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
      -DANDROID_ABI="$abi" \
      -DANDROID_PLATFORM="android-$ASSISTANT_API" \
      -DANDROID_STL=c++_static \
      -DCMAKE_BUILD_TYPE=Release \
      -DINFINIT_ASSISTANT=ON \
      -DINFINIT_LLM_BUILD_TESTS=OFF \
      -DINFINIT_LLM_VULKAN="${INFINIT_LLM_VULKAN:-OFF}"
    cmake --build "$abuild" -j "${JOBS:-$(nproc)}"
    cp "$abuild/libinfinit_llm.so" "$dest/libinfinit_llm.so"
    if [[ -x "$STRIP" ]]; then
      "$STRIP" --strip-unneeded "$dest/libinfinit_llm.so"
    fi
    echo "  -> $dest/libinfinit_llm.so"
  else
    rm -f "$dest/libinfinit_llm.so"
  fi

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
  echo "Offline pub get failed; refusing to fetch packages from the network." >&2
  exit 1
fi

dart_defines=()
if [[ "$RECOGNIZER" == 1 ]]; then
  dart_defines+=("--dart-define=INFINIT_NEURAL_SCANNER=true")
  if [[ "${INFINIT_NEURAL_REVIEW:-0}" == 1 ]]; then
    dart_defines+=("--dart-define=INFINIT_NEURAL_REVIEW=true")
  fi
fi

if (( ${#dart_defines[@]} )); then
  flutter build apk --release --no-pub --target-platform android-arm64,android-x64 \
    "${dart_defines[@]}" "$@"
else
  flutter build apk --release --no-pub --target-platform android-arm64,android-x64 \
    "$@"
fi

VERSION="$(sed -n 's/^version: \([^+]*\).*/\1/p' "$ROOT/app/pubspec.yaml")"
APK="$ROOT/app/build/app/outputs/flutter-apk/app-release.apk"
echo
echo "APK: $APK"
if [[ -f "$APK" ]]; then
  mkdir -p "$ROOT/release"
  cp "$APK" "$ROOT/release/infinit-$VERSION-android.apk"
  echo "Release APK: $ROOT/release/infinit-$VERSION-android.apk"
  "$ROOT/scripts/android/verify_apk_signature.sh" "$ROOT/release/infinit-$VERSION-android.apk"
fi

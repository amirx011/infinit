#!/usr/bin/env bash
# Guard: a release bundle must ship the Architecture 2 kernel, the assistant
# JSON C ABI, the bundled knowledge index and SQLite runtime, and Android ABI
# libraries must export the same C ABI.
#
# The general calculator lives in core/calc_kernel and the assistant contract
# lives in core/src/api; both are linked into libodecore.so.  A bundle built
# from a stale engine, or a packaging step that copies the wrong library, would
# silently lose these exports or the offline knowledge assets.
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

has_assistant_abi() {
  local lib="$1" sym syms
  syms="$(nm -D --defined-only "$lib" 2>/dev/null || true)"
  for sym in infinit_core_read_json infinit_core_validate_json infinit_free_result; do
    grep -q " ${sym}\$" <<<"$syms" || return 1
  done
  return 0
}

has_sqlite_abi() {
  local lib="$1" sym syms
  syms="$(nm -D --defined-only "$lib" 2>/dev/null || true)"
  for sym in sqlite3_libversion sqlite3_open_v2; do
    grep -q " ${sym}\$" <<<"$syms" || return 1
  done
  return 0
}

has_llm_abi() {
  local lib="$1" sym syms
  syms="$(nm -D --defined-only "$lib" 2>/dev/null || true)"
  for sym in infinit_llm_create infinit_llm_generate_begin \
             infinit_llm_device_caps_json; do
    grep -q " ${sym}\$" <<<"$syms" || return 1
  done
  return 0
}

check_clean_resolves() {
  local lib="$1" label="$2" missing
  if [[ ! -e "$lib" ]]; then
    bad "$label is missing"
    return
  fi
  missing="$(env -u INFINIT_LLM_LIB LD_LIBRARY_PATH="" ldd "$lib" 2>/dev/null \
    | awk '/not found/ {print $1}' || true)"
  if [[ -n "$missing" ]]; then
    bad "$label cannot resolve without LD_LIBRARY_PATH: $missing"
  else
    note "$label dependencies resolve without LD_LIBRARY_PATH"
  fi
}

check_bundle_assets() {
  local assets_dir="$1" label="$2"
  local db="$assets_dir/assets/assistant/knowledge/assistant_docs.sqlite"
  local manifest="$assets_dir/assets/assistant/knowledge/knowledge_manifest.json"
  if [[ -s "$db" && -s "$manifest" ]]; then
    note "$label knowledge assets present"
  else
    bad "$label is missing assistant_docs.sqlite or knowledge_manifest.json"
  fi
}

check_legal_dir() {
  local dir="$1" label="$2" name ok=1
  for name in LICENSE NOTICE THIRD_PARTY_NOTICES.md; do
    if [[ ! -s "$dir/$name" ]]; then
      bad "$label is missing $name"
      ok=0
    fi
  done
  for name in Apache-2.0.txt MIT.txt BSD-3-Clause.txt OFL-1.1.txt; do
    if [[ ! -s "$dir/licenses/$name" ]]; then
      bad "$label is missing licenses/$name"
      ok=0
    fi
  done
  if [[ "$ok" -eq 1 ]]; then
    note "$label ships LICENSE, NOTICE, THIRD_PARTY_NOTICES.md and licenses/"
  fi
}

check_no_copyleft_libs() {
  local dir="$1" label="$2" lib base ok=1 marker
  for lib in "$dir"/*.so*; do
    [[ -f "$lib" && ! -L "$lib" ]] || continue
    base="$(basename "$lib")"
    case "$base" in
      libavcodec*|libavformat*|libavutil*|libswscale*|libswresample*|\
      libavfilter*|libavdevice*|libpostproc*|libx264*|libx265*|\
      libgstreamer*|libgstvideo*|libgstaudio*|libgstbase*|libgstpbutils*|\
      libopencv_videoio*|libopencv_imgcodecs*)
        bad "$label contains copyleft-risk library $base"
        ok=0
        ;;
    esac
    for marker in "GNU General Public License" "GNU Lesser General Public License" \
                  "GPL-2.0" "GPL-3.0" "LGPL-2.1" "LGPL-3.0"; do
      if strings "$lib" 2>/dev/null | grep -qF "$marker"; then
        bad "$label/$base embeds copyleft marker: $marker"
        ok=0
      fi
    done
  done
  if [[ "$ok" -eq 1 ]]; then
    note "$label has no unexpected GPL/LGPL shared libraries"
  fi
}

echo "1. core shared library exports the kernel and assistant C ABIs"
CORE_LIB="core/build/lib/libodecore.so"
if [[ ! -e "$CORE_LIB" ]]; then
  note "skipped (build the core first)"
else
  if has_kernel_abi "$CORE_LIB"; then
    note "$CORE_LIB exports calc_kernel_*"
  else
    bad "$CORE_LIB does not export calc_kernel_*; a stale library is linked"
  fi
  if has_assistant_abi "$CORE_LIB"; then
    note "$CORE_LIB exports infinit_core_*"
  else
    bad "$CORE_LIB does not export infinit_core_read_json/validate_json/free_result"
  fi
fi

echo "2. sqlite3_flutter_libs is declared and knowledge assets are staged"
if grep -q '^[[:space:]]*sqlite3_flutter_libs:' app/pubspec.yaml &&
   grep -q '^  sqlite3_flutter_libs:' app/pubspec.lock; then
  note "sqlite3_flutter_libs is in pubspec.yaml and pubspec.lock"
else
  bad "sqlite3_flutter_libs is missing from pubspec.yaml or pubspec.lock"
fi
if grep -q '^[[:space:]]*- assets/assistant/knowledge/' app/pubspec.yaml; then
  note "knowledge assets are declared in pubspec.yaml"
else
  bad "assets/assistant/knowledge/ is not declared in pubspec.yaml"
fi
for asset in app/assets/assistant/knowledge/assistant_docs.sqlite \
             app/assets/assistant/knowledge/knowledge_manifest.json; do
  [[ -s "$asset" ]] || bad "$asset is missing or empty"
done

echo "3. Linux release bundle ships the same ABIs, assets and SQLite runtime"
BUNDLE="app/build/linux/x64/release/bundle"
BUNDLE_LIB="$BUNDLE/lib/libodecore.so"
if [[ ! -d "$BUNDLE" ]]; then
  note "skipped (no release bundle in app/build)"
else
  [[ -x "$BUNDLE/infinit" ]] || bad "$BUNDLE/infinit is missing"
  if [[ ! -f "$BUNDLE_LIB" ]]; then
    bad "$BUNDLE_LIB is missing"
  else
    has_kernel_abi "$BUNDLE_LIB" || bad "$BUNDLE_LIB does not export calc_kernel_*"
    has_assistant_abi "$BUNDLE_LIB" ||
      bad "$BUNDLE_LIB does not export infinit_core_*"
    note "$BUNDLE_LIB ABI checked"
  fi
  BUNDLE_LLM="$BUNDLE/lib/libinfinit_llm.so"
  if [[ ! -f "$BUNDLE_LLM" ]]; then
    bad "$BUNDLE_LLM is missing"
  else
    if has_llm_abi "$BUNDLE_LLM"; then
      note "$BUNDLE_LLM exports the assistant LLM C ABI"
    else
      bad "$BUNDLE_LLM does not export infinit_llm_create/generate/device_caps"
    fi
    if readelf -d "$BUNDLE_LLM" 2>/dev/null | grep -q '\$ORIGIN'; then
      note "$BUNDLE_LLM carries an \$ORIGIN rpath"
    else
      bad "$BUNDLE_LLM has no \$ORIGIN rpath"
    fi
  fi
  if readelf -d "$BUNDLE_LIB" 2>/dev/null | grep -q 'libonnxruntime\.so\.1'; then
    if [[ -f "$BUNDLE/lib/libonnxruntime.so.1" ]]; then
      note "libonnxruntime.so.1 is bundled beside libodecore"
    else
      bad "libonnxruntime.so.1 is missing from $BUNDLE/lib beside libodecore"
    fi
  fi
  if readelf -d "$BUNDLE_LIB" 2>/dev/null | grep -q '\$ORIGIN'; then
    note "$BUNDLE_LIB carries an \$ORIGIN rpath"
  else
    bad "$BUNDLE_LIB has no \$ORIGIN rpath"
  fi
  check_clean_resolves "$BUNDLE_LIB" "$BUNDLE_LIB"
  check_clean_resolves "$BUNDLE_LLM" "$BUNDLE_LLM"
  check_bundle_assets "$BUNDLE/data/flutter_assets" "$BUNDLE"
  if [[ -s "$BUNDLE/lib/libsqlite3.so" ]] &&
     has_sqlite_abi "$BUNDLE/lib/libsqlite3.so"; then
    note "$BUNDLE/lib/libsqlite3.so exports SQLite symbols"
  else
    bad "$BUNDLE/lib/libsqlite3.so is missing or is not SQLite (native sqlite3 runtime)"
  fi
  if [[ -x "$BUNDLE/infinit" ]]; then
    check_clean_resolves "$BUNDLE/infinit" "the runner"
  fi
fi

echo "4. Android ABI libraries export the same kernel and assistant ABIs"
JNI="app/android/app/src/main/jniLibs"
if [[ -d "$JNI" ]]; then
  found=0
  for abi in arm64-v8a x86_64; do
    lib="$JNI/$abi/libodecore.so"
    [[ -f "$lib" ]] || continue
    found=1
    if ! has_kernel_abi "$lib"; then
      bad "$lib does not export calc_kernel_*"
    elif ! has_assistant_abi "$lib"; then
      bad "$lib does not export infinit_core_read_json/validate_json/free_result"
    else
      note "$lib exports both C ABIs"
    fi
  done
  if [[ "$found" -eq 0 ]]; then
    bad "$JNI exists but contains no supported ABI libodecore.so"
  fi
else
  note "skipped (no staged Android jniLibs; run scripts/android/build_android.sh)"
fi

echo "5. Android release APK ships libodecore, SQLite and knowledge assets"
RELEASE_APK="app/build/app/outputs/flutter-apk/app-release.apk"
if [[ ! -f "$RELEASE_APK" ]]; then
  note "skipped (no release APK in app/build)"
else
  apk_entries="$(unzip -l "$RELEASE_APK")"
  if grep -q 'assets/flutter_assets/assets/assistant/knowledge/assistant_docs.sqlite' <<<"$apk_entries" &&
     grep -q 'assets/flutter_assets/assets/assistant/knowledge/knowledge_manifest.json' <<<"$apk_entries"; then
    note "APK knowledge assets present"
  else
    bad "$RELEASE_APK is missing bundled knowledge assets"
  fi
  for legal in LICENSE NATIVE_NOTICES.txt OFL-1.1.txt; do
    if grep -q "assets/flutter_assets/assets/legal/$legal" <<<"$apk_entries"; then
      note "APK legal asset $legal present"
    else
      bad "$RELEASE_APK is missing assets/flutter_assets/assets/legal/$legal"
    fi
  done
  if grep -q 'assets/flutter_assets/NOTICES.Z' <<<"$apk_entries"; then
    note "APK carries Flutter LicenseRegistry notices"
  else
    bad "$RELEASE_APK is missing Flutter LicenseRegistry NOTICES.Z"
  fi
  for abi in arm64-v8a x86_64; do
    if ! grep -q "lib/$abi/libodecore.so" <<<"$apk_entries"; then
      bad "$RELEASE_APK is missing lib/$abi/libodecore.so"
      continue
    fi
    if ! grep -q "lib/$abi/libsqlite3.so" <<<"$apk_entries"; then
      bad "$RELEASE_APK is missing lib/$abi/libsqlite3.so"
      continue
    fi
    tmp="$(mktemp -d)"
    unzip -p "$RELEASE_APK" "lib/$abi/libodecore.so" > "$tmp/libodecore.so"
    unzip -p "$RELEASE_APK" "lib/$abi/libsqlite3.so" > "$tmp/libsqlite3.so"
    if has_kernel_abi "$tmp/libodecore.so" && has_assistant_abi "$tmp/libodecore.so"; then
      note "APK lib/$abi/libodecore.so exports both C ABIs"
    else
      bad "APK lib/$abi/libodecore.so does not export both C ABIs"
    fi
    if has_sqlite_abi "$tmp/libsqlite3.so"; then
      note "APK lib/$abi/libsqlite3.so exports SQLite symbols"
    else
      bad "APK lib/$abi/libsqlite3.so does not export SQLite symbols"
    fi
    rm -rf "$tmp"
  done
fi

CANONICAL_LICENSES="$ROOT/docs/compliance/licenses"
echo "6. canonical legal texts and Android legal assets are present"
for legal in LICENSE NOTICE THIRD_PARTY_NOTICES.md; do
  if [[ -s "$ROOT/$legal" ]]; then
    note "$legal present"
  else
    bad "$legal is missing or empty"
  fi
done
for name in Apache-2.0.txt MIT.txt BSD-3-Clause.txt OFL-1.1.txt; do
  if [[ -s "$CANONICAL_LICENSES/$name" ]]; then
    note "docs/compliance/licenses/$name present"
  else
    bad "docs/compliance/licenses/$name is missing or empty"
  fi
done
if cmp -s "$ROOT/LICENSE" "$CANONICAL_LICENSES/Apache-2.0.txt"; then
  note "docs/compliance/licenses/Apache-2.0.txt matches LICENSE"
else
  bad "docs/compliance/licenses/Apache-2.0.txt differs from LICENSE"
fi
for legal in LICENSE NATIVE_NOTICES.txt OFL-1.1.txt; do
  if [[ -s "$ROOT/app/assets/legal/$legal" ]]; then
    note "Android asset app/assets/legal/$legal present"
  else
    bad "app/assets/legal/$legal is missing or empty"
  fi
done
if cmp -s "$CANONICAL_LICENSES/OFL-1.1.txt" "$ROOT/app/assets/legal/OFL-1.1.txt"; then
  note "app/assets/legal/OFL-1.1.txt matches docs/compliance/licenses/OFL-1.1.txt"
else
  bad "app/assets/legal/OFL-1.1.txt differs from docs/compliance/licenses/OFL-1.1.txt"
fi

echo "7. staged Linux bundles and packages carry legal texts and no GPL libs"
VERSION="$(sed -n 's/^version: \([^+]*\).*/\1/p' "$ROOT/app/pubspec.yaml")"
if [[ -d "$BUNDLE" ]]; then
  check_legal_dir "$BUNDLE" "Linux bundle"
  check_no_copyleft_libs "$BUNDLE/lib" "Linux bundle lib/"
else
  note "skipped Linux bundle legal check (no release bundle)"
fi
shopt -s nullglob
for pkg in "$ROOT"/dist/deb/infinit_"${VERSION}"-*_*; do
  [[ -d "$pkg" ]] || continue
  check_legal_dir "$pkg/usr/share/doc/infinit" "staged deb $(basename "$pkg")"
done
if [[ -d "$ROOT/dist/rpm/rpmbuild/BUILDROOT" ]]; then
  for buildroot in "$ROOT"/dist/rpm/rpmbuild/BUILDROOT/*infinit*; do
    [[ -d "$buildroot" ]] || continue
    check_legal_dir "$buildroot/usr/share/licenses/infinit" \
      "staged rpm $(basename "$buildroot")"
  done
fi
APPIMAGE_DIR="$ROOT/dist/appimage/infinit.AppDir"
if [[ -d "$APPIMAGE_DIR" ]] &&
   grep -q "\"version\":\"$VERSION\"" \
     "$APPIMAGE_DIR/usr/lib/infinit/data/flutter_assets/version.json" 2>/dev/null; then
  check_legal_dir "$APPIMAGE_DIR/usr/share/licenses/infinit" "staged AppImage"
  check_no_copyleft_libs "$APPIMAGE_DIR/usr/lib/infinit/lib" "staged AppImage lib/"
else
  note "skipped staged AppImage legal check (not present for $VERSION)"
fi
shopt -u nullglob

if [[ "$fail" -ne 0 ]]; then
  echo "check_packaging: FAILED" >&2
  exit 1
fi
echo "check_packaging: OK"

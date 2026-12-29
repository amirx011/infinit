#!/usr/bin/env bash
# Package the release Linux bundle as a single-file AppImage.
#
#   scripts/linux/package_appimage.sh
#
# The bundle keeps its Flutter layout inside usr/lib/infinit, because the
# runner looks for lib/ and data/ next to the executable.  AppRun hands over to
# that binary, so nothing has to be moved around at start time.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
MODE="${MODE:-release}"
VERSION="$(sed -n 's/^version: \([^+]*\).*/\1/p' "$ROOT/app/pubspec.yaml")"
BUNDLE="$ROOT/app/build/linux/x64/$MODE/bundle"
WORK="$ROOT/dist/appimage"
APPDIR="$WORK/infinit.AppDir"
ICON="$ROOT/app/assets/branding/infinit-icon-256.png"
DESKTOP="$ROOT/scripts/linux/infinit.desktop"

[[ -n "$VERSION" ]] || { echo "Could not read the version from pubspec.yaml." >&2; exit 1; }
if [[ ! -x "$BUNDLE/infinit" ]]; then
  echo "Bundle not found: $BUNDLE" >&2
  echo "Run scripts/linux/build_linux.sh first." >&2
  exit 1
fi

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/lib/infinit" "$APPDIR/usr/share/applications" \
  "$APPDIR/usr/share/icons/hicolor/256x256/apps" \
  "$APPDIR/usr/share/licenses/infinit"
cp -a "$BUNDLE/." "$APPDIR/usr/lib/infinit/"
rm -rf "$APPDIR/usr/lib/infinit/README.md" \
  "$APPDIR/usr/lib/infinit/LICENSE" \
  "$APPDIR/usr/lib/infinit/NOTICE" \
  "$APPDIR/usr/lib/infinit/THIRD_PARTY_NOTICES.md" \
  "$APPDIR/usr/lib/infinit/licenses"
install -m644 "$DESKTOP" "$APPDIR/usr/share/applications/infinit.desktop"
install -m644 "$ICON" "$APPDIR/usr/share/icons/hicolor/256x256/apps/infinit.png"
install -m644 "$ROOT/LICENSE" "$APPDIR/usr/share/licenses/infinit/LICENSE"
install -m644 "$ROOT/NOTICE" "$APPDIR/usr/share/licenses/infinit/NOTICE"
install -m644 "$ROOT/THIRD_PARTY_NOTICES.md" \
  "$APPDIR/usr/share/licenses/infinit/THIRD_PARTY_NOTICES.md"
cp -a "$ROOT/docs/compliance/licenses" "$APPDIR/usr/share/licenses/infinit/licenses"

# appimagetool reads the entry and the icon from the AppDir root.
cp "$DESKTOP" "$APPDIR/infinit.desktop"
cp "$ICON" "$APPDIR/infinit.png"
cat > "$APPDIR/AppRun" <<'LAUNCHER'
#!/bin/sh
HERE="${APPDIR:-$(dirname "$(readlink -f "$0")")}"
exec "$HERE/usr/lib/infinit/infinit" "$@"
LAUNCHER
chmod 755 "$APPDIR/AppRun"

# Must match docs/compliance/third_party_manifest.json (appimagetool pin).
APPIMAGETOOL_VERSION="1.9.1"
APPIMAGETOOL_SHA256="ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0"
APPIMAGETOOL_URL="https://github.com/AppImage/appimagetool/releases/download/${APPIMAGETOOL_VERSION}/appimagetool-x86_64.AppImage"

TOOL="${APPIMAGETOOL:-}"
if [[ -z "$TOOL" ]]; then
  CACHE="$WORK/tool-${APPIMAGETOOL_VERSION}"
  ARCHIVE="$CACHE/appimagetool-x86_64.AppImage"
  mkdir -p "$CACHE"
  if [[ ! -f "$ARCHIVE" ]]; then
    curl -fsSL --retry 3 -o "$ARCHIVE.part" "$APPIMAGETOOL_URL"
    mv "$ARCHIVE.part" "$ARCHIVE"
  fi
  if ! printf '%s  %s\n' "$APPIMAGETOOL_SHA256" "$ARCHIVE" | sha256sum -c -; then
    echo "appimagetool checksum mismatch; refusing to execute" >&2
    rm -f "$ARCHIVE"
    exit 1
  fi
  chmod +x "$ARCHIVE"
  # FUSE is not available everywhere, so unpack the tool and call it directly.
  if [[ ! -x "$CACHE/squashfs-root/AppRun" ]]; then
    rm -rf "$CACHE/squashfs-root"
    ( cd "$CACHE" && ./appimagetool-x86_64.AppImage --appimage-extract > /dev/null )
  fi
  TOOL="$CACHE/squashfs-root/AppRun"
fi

OUT="$ROOT/dist/infinit-$VERSION-x86_64.AppImage"
rm -f "$OUT"
ARCH=x86_64 "$TOOL" "$APPDIR" "$OUT"
chmod 755 "$OUT"

mkdir -p "$ROOT/release"
cp "$OUT" "$ROOT/release/"
printf '  %-16s %s\n' "AppImage" "$(du -h "$OUT" | cut -f1)  $(basename "$OUT")"

#!/usr/bin/env bash
# Package the release Linux bundle as a Debian package for Debian, Ubuntu and
# Mint.
#
#   scripts/linux/package_deb.sh
#
# The bundle is installed under /usr/lib/infinit with /usr/bin/infinit as a
# symlink, because the Flutter runner loads lib/ and data/ from the directory
# of the executable, and /proc/self/exe resolves the symlink back there.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
MODE="${MODE:-release}"
VERSION="$(sed -n 's/^version: \([^+]*\).*/\1/p' "$ROOT/app/pubspec.yaml")"
# A rebuilt bundle with the same version and revision is byte-different but has
# the same name, so dpkg reports "already installed" and keeps the old files.
# Local rebuilds can pass DEB_REVISION=2, 3, ... to make the package an upgrade.
REVISION="${DEB_REVISION:-1}"
BUNDLE="$ROOT/app/build/linux/x64/$MODE/bundle"
WORK="$ROOT/dist/deb"
ARCH="${DEB_ARCH:-amd64}"
PACKAGE="infinit_${VERSION}-${REVISION}_${ARCH}"

[[ -n "$VERSION" ]] || { echo "Could not read the version from pubspec.yaml." >&2; exit 1; }
if [[ ! -x "$BUNDLE/infinit" ]]; then
  echo "Bundle not found: $BUNDLE" >&2
  echo "Run scripts/linux/build_linux.sh first." >&2
  exit 1
fi
if ! command -v dpkg-deb > /dev/null 2>&1; then
  echo "dpkg-deb is missing. Install it with:" >&2
  echo "  Debian/Ubuntu:  sudo apt install dpkg" >&2
  echo "  Fedora:         sudo dnf install dpkg" >&2
  exit 1
fi

ROOTDIR="$WORK/$PACKAGE"
rm -rf "$ROOTDIR"
mkdir -p "$ROOTDIR/DEBIAN" \
  "$ROOTDIR/usr/lib/infinit" \
  "$ROOTDIR/usr/bin" \
  "$ROOTDIR/usr/share/applications" \
  "$ROOTDIR/usr/share/icons/hicolor/256x256/apps" \
  "$ROOTDIR/usr/share/doc/infinit"

cp -a "$BUNDLE"/. "$ROOTDIR/usr/lib/infinit/"
rm -rf "$ROOTDIR/usr/lib/infinit/README.md" \
  "$ROOTDIR/usr/lib/infinit/LICENSE" \
  "$ROOTDIR/usr/lib/infinit/NOTICE" \
  "$ROOTDIR/usr/lib/infinit/THIRD_PARTY_NOTICES.md" \
  "$ROOTDIR/usr/lib/infinit/licenses"
install -Dm644 "$ROOT/LICENSE" "$ROOTDIR/usr/share/doc/infinit/LICENSE"
install -Dm644 "$ROOT/NOTICE" "$ROOTDIR/usr/share/doc/infinit/NOTICE"
install -Dm644 "$ROOT/THIRD_PARTY_NOTICES.md" \
  "$ROOTDIR/usr/share/doc/infinit/THIRD_PARTY_NOTICES.md"
cp -a "$ROOT/docs/compliance/licenses" "$ROOTDIR/usr/share/doc/infinit/licenses"
ln -sf /usr/lib/infinit/infinit "$ROOTDIR/usr/bin/infinit"
install -Dm644 "$ROOT/scripts/linux/infinit.desktop" \
  "$ROOTDIR/usr/share/applications/infinit.desktop"
install -Dm644 "$ROOT/app/assets/branding/infinit-icon-256.png" \
  "$ROOTDIR/usr/share/icons/hicolor/256x256/apps/infinit.png"

INSTALLED_KB="$(du -sk --exclude=DEBIAN "$ROOTDIR" | cut -f1)"
cat > "$ROOTDIR/DEBIAN/control" <<CONTROL
Package: infinit
Version: ${VERSION}-${REVISION}
Section: education
Priority: optional
Architecture: ${ARCH}
Maintainer: infinit <noreply@infinit.local>
Installed-Size: ${INSTALLED_KB}
Depends: libgtk-3-0, libstdc++6
Homepage: https://github.com/amirx011/infinit
Description: Differential equations and calculus workbench
 infinit solves differential equations, calculus and linear algebra
 problems symbolically and shows every step that produced the answer. It
 runs offline and needs no account.
CONTROL

mkdir -p "$ROOT/release"
DEB="$ROOT/release/$PACKAGE.deb"
dpkg-deb --build --root-owner-group "$ROOTDIR" "$DEB" > "$WORK/dpkg-deb.log" 2>&1 || {
  echo "dpkg-deb failed; the log follows." >&2
  tail -30 "$WORK/dpkg-deb.log" >&2
  exit 1
}

printf '  %-16s %s\n' "Debian package" "$(du -h "$DEB" | cut -f1)  $(basename "$DEB")"

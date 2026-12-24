#!/usr/bin/env bash
# The product, the badge, the bundled licence text and the About page must all
# say Apache-2.0.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
fail() { echo "check_license: $*" >&2; exit 1; }

grep -q "Apache License" "$ROOT/LICENSE" || fail "LICENSE is not Apache"
grep -q "Version 2.0" "$ROOT/LICENSE" || fail "LICENSE is not version 2.0"
grep -q "license-Apache%202.0" "$ROOT/README.md" || fail "README badge is not Apache-2.0"
grep -q "Apache License 2.0" "$ROOT/README.md" || fail "README license section is not Apache-2.0"
cmp -s "$ROOT/LICENSE" "$ROOT/app/assets/legal/LICENSE" || \
  fail "app/assets/legal/LICENSE drifted from LICENSE"
grep -q "Apache License" "$ROOT/NOTICE" || fail "NOTICE does not name the licence"
grep -q "LicenseRegistry.addLicense" "$ROOT/app/lib/main.dart" || \
  fail "the app does not register its own licence with LicenseRegistry"
# The licence entry point may live in Settings or About; both are reachable
# from the drawer.  About uses showLicensePage, which includes the app's own
# Apache-2.0 entry registered by registerAppLicence().
if ! grep -q "LicencesPage" "$ROOT/app/lib/src/features/settings/pages/settings_page.dart" && \
   ! grep -q "showLicensePage" "$ROOT/app/lib/src/features/about/pages/about_page.dart"; then
  fail "neither Settings nor About opens the licence page"
fi
grep -q "showLicensePage" "$ROOT/app/lib/src/features/about/pages/licenses_page.dart" || \
  fail "the licence page does not list the third-party packages"

for component in Flutter flutter_math_fork ffi file_selector image cupertino_icons \
                 crypto webview_flutter sqlite3 sqlite3_flutter_libs \
                 Vazirmatn "Space Grotesk" stb_image OpenCV ONNX \
                 llama.cpp ggml; do
  grep -qi -- "$component" "$ROOT/THIRD_PARTY_NOTICES.md" || \
    fail "THIRD_PARTY_NOTICES.md does not list $component"
done

NATIVE_NOTICES="$ROOT/app/assets/legal/NATIVE_NOTICES.txt"
[ -f "$NATIVE_NOTICES" ] || fail "app/assets/legal/NATIVE_NOTICES.txt is missing"
grep -q "Apache License" "$NATIVE_NOTICES" || \
  fail "NATIVE_NOTICES.txt has no Apache License text"
grep -q "MIT License" "$NATIVE_NOTICES" || \
  fail "NATIVE_NOTICES.txt has no MIT License text"
for component in stb_image "ONNX Runtime" OpenCV llama.cpp ggml; do
  grep -qi -- "$component" "$NATIVE_NOTICES" || \
    fail "NATIVE_NOTICES.txt does not list $component"
done

python3 "$ROOT/scripts/audit/check_license_policy.py" --root "$ROOT"
echo "check_license: OK"

# Myket upload bundle

Everything the store form asks for, and where it comes from.

The asset pack itself is documented in `docs/store/myket/README.md`; this file
is the upload checklist.

## Package

| | |
|---|---|
| Package | `ir.infinit` |
| Version | `MAJOR.MINOR.PATCH` from `app/pubspec.yaml`, moved on by `scripts/common/bump_version.py` |
| File for Myket | `release/infinit-<version>-android-fa.apk` |
| File for everyone else | `release/infinit-<version>-android.apk` |
| Size | about 82 MB, one universal APK (the per-ABI files are smaller) |
| ABIs | `arm64-v8a`, `x86_64` (no 32-bit ARM: the exact engine needs `__int128`) |
| Minimum API | 24 |

The Persian file is the same build with
`--dart-define=INFINIT_DEFAULT_LOCALE=fa`, so the first launch is Persian and
the language switcher still lists every language. The user interface and the
engine are identical.

Check the signature before uploading; Myket rejects a debug-signed APK:

```bash
scripts/android/verify_apk_signature.sh release/infinit-*-android-fa.apk
```

It must print `CN=Infinit Lab` (the published keystore's legacy signer DN) and exit zero. Keep `app/android/infinit-release.jks`
and `app/android/key.properties` backed up: an update is only installable over
the published app when it carries the same key.

**The APK must be built after the UI changes.** No release artifact was rebuilt
in the redesign pass; building is the owner's call.

## Text

- `docs/store/myket/listing-fa.md` - Persian listing, sections for the short
  description, the full description, what's new and keywords.
- `docs/store/myket/listing-fa.txt` - the same full description as plain text.
- `docs/store/myket/listing-fa-short.txt` - short description, two lines.
- `docs/store/myket/listing-en.md` - English version.

Every line in the `.txt` files starts with U+200F (right-to-left mark) so the
store does not reorder a line that begins with a Latin word such as
`infinit`. Keep that character when editing.

## Images

Ten scenes are captured in light and dark Persian for Myket. Every scene has
the same name in both sets, so the story is the same in either theme.

| File | Size | Shows |
|---|---|---|
| `docs/store/myket/screenshots/01-home.png` | 1080 × 1920 | Lab home subject map with six area cards |
| `docs/store/myket/screenshots/02-result.png` | 1080 × 1920 | A solved equation and its steps |
| `docs/store/myket/screenshots/03-graph.png` | 1080 × 1920 | Direction field and solution curves |
| `docs/store/myket/screenshots/04-scan.png` | 1080 × 1920 | Scan review, "check what we read" |
| `docs/store/myket/screenshots/05-ink.png` | 1080 × 1920 | Handwriting board |
| `docs/store/myket/screenshots/06-matrix.png` | 1080 × 1920 | Linear-algebra matrix workbench |
| `docs/store/myket/screenshots/07-curve.png` | 1080 × 1920 | 3D space curve |
| `docs/store/myket/screenshots/08-surface.png` | 1080 × 1920 | Parametric surface |
| `docs/store/myket/screenshots/09-settings.png` | 1080 × 1920 | Theme, locale and reading settings |
| `docs/store/myket/screenshots/10-about.png` | 1080 × 1920 | Version, licence and privacy |
| `docs/store/myket/screenshots/dark/01-home.png` … `10-about.png` | 1080 × 1920 | The same ten scenes in dark mode |
| `docs/store/myket/screenshots/en/01-home.png` … `10-about.png` | 1080 × 1920 | The English reference set |
| `docs/store/myket/icon/icon-512.png` | 512 × 512 | Launcher icon |
| `docs/store/myket/banner/social-preview-1280x640.png` | 1280 × 640 | Cover / social preview |

Myket's panel was not read in this pass (the owner waived it); if it rejects a
size, re-export from `scripts/common/make_store_assets.py` rather than editing an
image by hand.

## GitHub images

The repository keeps two README images (`docs/images/overview.png` and
`docs/images/mobile.png`) and a ten-shot English gallery in
`docs/images/github/`: five phone shots and five desktop shots. Myket is
Persian; GitHub is English.

```bash
scripts/common/regenerate_github_images.sh
```

The script captures the English widget screens, then rebuilds the hero, the
phone pair and the gallery.

## Regenerate

```bash
cd app && INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
cd .. && python3 scripts/common/make_store_assets.py
```

Captions live in `docs/store/myket/captions.json`. Raw captures land in
`docs/store/captures/` (`fa-light`, `fa-dark`, `en-light`, `en-dark`,
`en-extra`) and are ignored by Git. The capture test deletes that directory
first, so a scene that is renamed or removed cannot leave a stale image behind,
and `make_store_assets.py` clears the framed scene files before writing.

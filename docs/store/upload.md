# Myket upload bundle

Everything the store form asks for, and where it comes from.

The asset pack itself is documented in `docs/store/myket/README.md`; this file
is the upload checklist.

## Package

| | |
|---|---|
| Package | `ir.infinit` |
| Version | `MAJOR.MINOR.PATCH` from `app/pubspec.yaml`, moved on by `scripts/bump_version.py` |
| File for Myket | `release/infinit-lab-<version>-android-fa.apk` |
| File for everyone else | `release/infinit-lab-<version>-android.apk` |
| Size | about 230 MB, one universal APK (the per-ABI files are smaller) |
| ABIs | `arm64-v8a`, `armeabi-v7a`, `x86_64` |
| Minimum API | 24 |

The Persian file is the same build with
`--dart-define=INFINIT_DEFAULT_LOCALE=fa`, so the first launch is Persian and
the language switcher still lists every language. The user interface and the
engine are identical.

Check the signature before uploading; Myket rejects a debug-signed APK:

```bash
scripts/verify_apk_signature.sh release/infinit-lab-*-android-fa.apk
```

It must print `CN=Infinit Lab` and exit zero. Keep `app/android/infinit-release.jks`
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
`Infinit Lab`. Keep that character when editing.

## Images

| File | Size | Shows |
|---|---|---|
| `docs/store/myket/screenshots/01-home.png` | 1080 × 1920 | Lab home with the Ask bar |
| `docs/store/myket/screenshots/02-result.png` | 1080 × 1920 | A solved equation and its steps |
| `docs/store/myket/screenshots/03-graph.png` | 1080 × 1920 | Direction field and solution curves |
| `docs/store/myket/screenshots/04-scan.png` | 1080 × 1920 | Scan review, "check what we read" |
| `docs/store/myket/screenshots/05-ink.png` | 1080 × 1920 | Handwriting board |
| `docs/store/myket/screenshots/06-matrix.png` | 1080 × 1920 | Linear-algebra matrix workbench |
| `docs/store/myket/screenshots/07-study.png` | 1080 × 1920 | Study article |
| `docs/store/myket/screenshots/08-dark.png` | 1080 × 1920 | Dark theme in Persian |
| `docs/store/myket/icon/icon-512.png` | 512 × 512 | Launcher icon |
| `docs/store/myket/banner/social-preview-1280x640.png` | 1280 × 640 | Cover / social preview |

The English set is in `docs/store/myket/screenshots/en/`. Myket's panel was not
read in this pass (the owner waived it); if it rejects a size, re-export from
`scripts/make_store_assets.py` rather than editing an image by hand.

## Regenerate

```bash
cd app && INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
cd .. && python3 scripts/make_store_assets.py
```

Captions live in `docs/store/myket/captions.json`. Raw captures are written to
`docs/store/myket/screenshots/raw/` and are ignored by Git.

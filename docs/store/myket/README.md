# Myket asset pack

Everything the Myket listing shows, generated from the real widget tree so it
cannot drift from the app. Nothing here is uploaded automatically; the owner
uploads the files.

## What is in the pack

| Path | Size | Use |
|---|---|---|
| `screenshots/01-home.png` … `08-dark.png` | 1080 × 1920 | Persian light set, primary. Upload in this order: the first two are the ones most people see. |
| `screenshots/dark/01-home.png` … `08-settings.png` | 1080 × 1920 | Persian dark set, same eight scenes in the same order. |
| `screenshots/en/01-home.png` … `06-matrix.png` | 1080 × 1920 | English set, secondary. |
| `icon/icon-512.png`, `icon/icon-1024.png` | 512, 1024 | Launcher icon, from `app/assets/branding/`. |
| `banner/social-preview-1280x640.png` | 1280 × 640 | GitHub social preview and store cover, black graph-paper tile. |
| `listing-fa.md`, `listing-fa.txt` | — | Persian listing text (the `.txt` carries the U+200F marks for pasting). |
| `listing-en.md` | — | English listing text. |

The screenshots are framed on the app's own paper palette with one plain
Persian caption; the frame is a vector rounded rectangle, not a phone brand
mock-up. Scenes, in order: Lab home, a solved equation, the direction field,
scan review, the ink board, a matrix workbench, a study article, the dark
theme; the dark set repeats the first seven scenes and ends on the appearance
settings instead of the theme demo.

## Regenerate

From the repository root, with the pinned Flutter SDK:

```bash
cd app && INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
cd .. && python3 scripts/make_store_assets.py
```

The first command writes 28 raw captures to
`screenshots/raw/` (ignored by Git). The second frames the three sets, writes
the icon copies, the banner, the two README images under `docs/images/`
(`overview.png` is the positioning hero; `mobile.png` is the tilted light/dark
phone pair) and both contact sheets at `docs/ui/screenshots/phase-8/`.

Pillow must be built with libraqm; the script stops instead of drawing
disconnected Persian letters if it is not. The solve-time badge in the answer
shot is measured on the capture host, so it can differ by a millisecond
between runs; it is the only part of the set that is not byte-stable.

## Before uploading

- The APK on Myket must be built from the same commit as these screenshots,
  with the version in `app/pubspec.yaml`, and signed with
  `app/android/infinit-release.jks` (`scripts/verify_apk_signature.sh`).
- Myket's panel sizes were not checked in this pass: the owner waived them.
  If the panel rejects a size, re-export from the same script at the size it
  asks for rather than editing an image by hand.

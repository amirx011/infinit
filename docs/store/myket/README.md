# Myket asset pack

Everything the Myket listing shows, generated from the real widget tree so it
cannot drift from the app. Nothing here is uploaded automatically; the owner
uploads the files.

## What is in the pack

| Path | Size | Use |
|---|---|---|
| `screenshots/01-home.png` … `10-about.png` | 1080 × 1920 | Persian light set, primary. Upload in this order: the first two are the ones most people see. |
| `screenshots/dark/01-home.png` … `10-about.png` | 1080 × 1920 | Persian dark set, the same ten scenes in the same order. |
| `screenshots/en/01-home.png` … `10-about.png` | 1080 × 1920 | English set, secondary. |
| `icon/icon-512.png`, `icon/icon-1024.png` | 512, 1024 | Launcher icon, from `app/assets/branding/`. |
| `banner/social-preview-1280x640.png` | 1280 × 640 | GitHub social preview and store cover, black graph-paper tile. |
| `listing-fa.md`, `listing-fa.txt` | — | Persian listing text (the `.txt` carries the U+200F marks for pasting). |
| `listing-en.md` | — | English listing text. |

The screenshots are framed on the app's own paper palette with one plain
Persian caption; the frame is a vector rounded rectangle, not a phone brand
mock-up. The ten scenes are the Lab home, a solved equation, the direction
field, scan review, the ink board, a matrix tool page, a 3D curve, a
parametric surface, settings and about. The dark set repeats them in order.

## Regenerate

From the repository root, with the pinned Flutter SDK:

```bash
cd app && INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
cd .. && python3 scripts/common/make_store_assets.py
```

The first command deletes and rewrites the intermediate captures under
`docs/store/captures/` (ignored by Git); a dropped scene cannot leave a stale
image behind. The second frames the three sets, writes the icon copies and the
banner, refreshes both contact sheets at
`docs/ui/screenshots/phase-8/`, and clears the framed scene files before
writing.

The GitHub images are built separately, in English:

```bash
scripts/common/regenerate_github_images.sh
```

That script captures the app again and rebuilds `docs/images/overview.png`,
`docs/images/mobile.png` and the gallery under `docs/images/github/`: five
phone shots and five desktop shots, all English.

Pillow must be built with libraqm; the script stops instead of drawing
disconnected Persian letters if it is not. The solve-time badge in the answer
shot is measured on the capture host, so it can differ by a millisecond
between runs; it is the only part of the set that is not byte-stable.

## Before uploading

- The APK on Myket must be built from the same commit as these screenshots,
  with the version in `app/pubspec.yaml`, and signed with
  `app/android/infinit-release.jks` (`scripts/android/verify_apk_signature.sh`).
- Myket's panel sizes were not checked in this pass: the owner waived them.
  If the panel rejects a size, re-export from the same script at the size it
  asks for rather than editing an image by hand.

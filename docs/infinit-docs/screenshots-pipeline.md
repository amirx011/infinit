# Store and README screenshot pipeline (archive)

Moved out of the engineering skill on 2026-12-17. Reference material, not the day-to-day rule set.

### 5.5 Store and README screenshots

Two audiences, one capture run; never mock a screen:

- **Myket:** 10 Persian scenes in light and the same 10 in dark, 1080×1920,
  framed on the app's paper palette with one Persian caption. Persian only.
- **GitHub README:** English only. Two composites
  (`docs/images/overview.png`, `docs/images/mobile.png`) plus 10 local gallery
  images in `docs/images/github/` (ignored by Git): five phone shots and five
  desktop shots. Each desktop frame carries the brand mark and wordmark in a
  footer strip, with a large faint mark bleeding off the bottom-right corner.

The harness is `app/test/store_screens_test.dart`:

```bash
cd app
INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart
```

A full run deletes `docs/store/captures/` first, then writes `fa-light`,
`fa-dark`, `en-light`, `en-dark` and `en-extra`. A renamed or dropped scene
therefore cannot leave a stale image. `INFINIT_CAPTURE_KEEP=1` keeps the tree
for focused iteration only and is never used for a release. The ten scenes are
home, a solved equation, the direction field, scan review, the ink board, a
matrix determinant, a 3D curve, a parametric surface, settings and about. A
full run takes about 46 seconds.

Framing:

- `python3 scripts/common/make_store_assets.py` builds the three Myket sets,
  the icon copies, the banner and both contact sheets, and clears stale framed
  files before writing. Pillow must be built with libraqm; the script stops
  instead of drawing disconnected Persian letters.
- `scripts/common/regenerate_github_images.sh` is the standalone GitHub entry
  point. It resolves Flutter from `PATH` or `$FLUTTER_SDK`, exports the ONNX
  Runtime loader path, captures the English screens and calls
  `make_github_assets.py`. The desktop row needs its own `en-extra` captures:
  a solved equation with the solution path, a matrix answer, a 3D curve, a
  parametric surface and settings. Curve and surface need a scroll before the
  shot, or the plot is below the fold.
- `make_github_assets.py` imports the framing helpers from
  `make_store_assets.py`; run both from the repo root. Desktop frames are wider,
  so they get `frame_desktop_shot` rather than `frame_shot`, and after framing
  each one shows the brand mark.

Raw captures and generated framed sets are ignored by Git (`/docs/store/`,
`/docs/ui/screenshots/`, `/docs/images/github/`); only the two README composites
stay tracked. Captions live in `scripts/common/store_captions.json` (three
groups of ten scenes, Persian and English). The Persian Myket upload folder
outside the repo, `~/Desktop/myket-fa/`, is refreshed by its `regenerate.sh`
(captures, frames, icon, banner and listings).

Never run `dart format` across all of `app/lib/main.dart`; it rewrites unrelated
code and buries the real diff. Format only the files the change touched, or skip
it when the file was already unformatted.

Verify an APK without installing it:

```bash
unzip -p app.apk assets/flutter_assets/assets/study/study_site.html | sha256sum
sha256sum app/assets/study/study_site.html
unzip -p app.apk lib/arm64-v8a/libapp.so | strings | grep examples-toggle
bash scripts/verify_apk_signature.sh app.apk
```

The two hashes must match, the key proves the Dart change reached the AOT
snapshot, and the signer must match the release certificate.

---


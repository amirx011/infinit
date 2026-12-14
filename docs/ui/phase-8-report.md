# Phase 8 report — brand assets, README and the Myket pack

Status: **done for everything this host can produce.** The store images, icon
exports, banner, README rewrite and generator scripts are in the tree. No APK,
installer or RPM was rebuilt (owner's rule), so "the icon really ships" is
verified in the packaging scripts and assets, not by opening a built artifact.

## 1. Logo rollout

The brand pass (`cca3003`) replaced the navy mark with the flat black
graph-paper tile and regenerated every launcher size. What phase 8 checked:

- `app/assets/branding/` holds the new `infinit-icon-*` PNG/SVG/ICO set; no
  pre-redesign icon remains.
- Android adaptive, monochrome and legacy icons, the Linux `.desktop` entry
  and the Windows `.ico` all point at the new files.
- `scripts/linux/install_linux.sh`, `scripts/linux/package_appimage.sh` and `scripts/linux/package_rpm.sh` still
  reference `infinit-icon-256.png` and the SVG, which exist.
- In-app `InfinitMark` is a `BlendMode.srcIn` tint of the same path, so the
  header and the About page cannot drift from the launcher tile.

Contact sheet: `docs/brand/contact-sheet.png`.

## 2. Scripted screenshots

`app/test/store_screens_test.dart` drives the real widget tree with fixed
inputs and fixed settings, and writes PNGs only when `INFINIT_CAPTURE=1`; the
normal suite skips it. It covers eight Persian scenes at phone width (390 ×
844) plus a six-shot English set and two larger breakpoints for the README.

Two seams make the shots honest rather than mocked:

- `HandwritingBoardPage.debugInk` seeds board-coordinate strokes so the ink
  shot shows a real “x² + 1” without a device camera.
- `ScanFlowPage.debugResult` supplies the recognizer output; the review screen
  is the real one, including the reader name and the low-confidence marks.

Raw captures land in `docs/store/myket/screenshots/raw/` (14 files, 6.6 MB).
They are intermediate and ignored by Git.

## 3. Store and README assets

`scripts/common/make_store_assets.py` frames the raws, draws the captions and exports
everything. Captions live in `docs/store/myket/captions.json` (Persian and
English), not in the script, because the i18n guard forbids Persian in Python.

| Output | Count | Size |
|---|---|---|
| `docs/store/myket/screenshots/*.png` | 8 | 1080 × 1920 |
| `docs/store/myket/screenshots/en/*.png` | 6 | 1080 × 1920 |
| `docs/store/myket/icon/icon-{512,1024}.png` | 2 | 512, 1024 |
| `docs/store/myket/banner/social-preview-1280x640.png` | 1 | 1280 × 640 |
| `docs/images/{overview,answer,graph,scan,ink}.png` | 5 | app screenshots for the README |
| `docs/ui/screenshots/phase-8/contact-sheet.png` | 1 | 4 × 2 grid of the Persian set |

The frame is a vector rounded rectangle sized from the image width, so the same
function frames a 268 px banner shot and a 760 px store shot. Captions use
Vazirmatn with raqm shaping; the script aborts if Pillow cannot shape Arabic.

## 4. README

`README.md` was rewritten around the new app:

- Hero: a desktop shot; then three phone shots (answer, scan review, ink board)
  and the direction field.
- Module sections now say what each area contains: the ODE families by name,
  what the calculus group covers, the 30 linear-algebra workbenches in six
  groups, and the model/transform group.
- Interface section describes the header, drawer, command palette, two-pane
  workbench and the twelve languages.
- Removed the stale claim that implicit multiplication needs an explicit `*`;
  the engine accepts `2x` (UI-017).
- Study library count corrected to nineteen articles; the old store text said
  thirteen.
- Scanner paragraph keeps the measured numbers (15.3 % exact handwriting, 83 %
  printed) and the reason the template scanner stays in front.

## 5. Bugs found while capturing, and fixed

These were found by looking at the produced images, not by a failing test.

| Symptom | Cause | Fix | Pinned by |
|---|---|---|---|
| “Parser Error: Expected group after `\sqrt`” in the ink palette | The palette sent a bare `\sqrt` to `Math.tex` | Palette emits `\sqrt{\ }`, and the chip falls back to its glyph (`√`) if a symbol fails to typeset | `test/board_test.dart`, capture shot 05 |
| Persian/Arabic home title rendered as empty boxes and left-aligned | `_Header` forced `SpaceGrotesk` and LTR on the home title | Wordmark face only for LTR locales; RTL titles use Vazirmatn and the locale direction | 12 refreshed home goldens |
| Matrix cells read right-to-left under RTL, so `1,2 / 3,4` appeared swapped | The grid inherited the interface direction | The grid is wrapped in `Directionality(textDirection: ltr)`; labels stay RTL | `test/matrix_input_test.dart` |
| Legend read `(4.29-, 0)` instead of `(-4.29, 0)` | The numeric point was a weak run inside an RTL sentence, so the minus moved | Wrap the point in a first-strong LTR isolate (U+2066…U+2069) | capture shot 03 and the contact sheet |

## 6. Quality check

Every produced image was opened and inspected:

- 1080 × 1920, phone content at 2× density; no clipped caption, no tofu.
- Persian captions right-aligned with a short accent rule; English left-aligned
  with the same rule, same type scale.
- Phone frames identical across the set; the dark shot keeps the light paper
  background so the set reads as one campaign.
- No personal data, no debug banner, no test-only placeholder text.
- The matrix shot now reads `1 2 / 3 4`, the ink shot shows the radical chip
  as `√` rather than an error, and the graph legend keeps `(-4.29, 0)` in
  order.

## 7. Verification

| Check | Result |
|---|---|
| `flutter analyze --no-pub` | No issues |
| `flutter test --no-pub` | 487 passing, 12 skipped |
| Golden matrix | 36 goldens, 12 refreshed after the header fix |
| `check_i18n.sh` | 6 passing |
| `check_docs.sh` | OK |
| `check_versions.sh` | OK (app 1.0.9+109, engine 1.0.0) |

## 8. Not done, not claimed

- **No artifact was rebuilt.** The APK and installers on disk predate these UI
  edits, so the store APK is not evidenced here. Building them is the owner's
  call (`build_android.sh`, `build_linux.sh`, `package_*` were not run).
- **Myket panel limits were not read.** The owner waived that step; sizes are
  1080 × 1920 / 512 / 1024 / 1280 × 640 and are documented in
  `docs/store/myket-requirements.md`.
- **Screenshots are rendered, not photographed on a device.** Sizes and pixel
  density match a phone, but system bars and a real camera preview are absent
  by design.
- **Windows and Linux installers were not opened**, so the icon is verified in
  the assets and scripts only.

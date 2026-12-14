# Verification report — UI rebuild pass

Date: 2026-12-01
Commit base: `b5d4308` (`main`, release 1.0.9) plus the UI and phase-8 work
Host: Fedora Linux, Flutter SDK `$HOME/toolchains/flutter-sdk/bin` (3.47.8),
run with `--no-pub` so `pubspec.lock` is not rewritten.

This pass implemented phases 0–8 of `INFINIT_UI_UX_PLAN.md` on top of the
existing engine: the design system, shell, Solve/Result, all workbenches, Scan
and Ink, History/About, the brand rollout, the README rewrite and the Myket
asset pack. Phase 6 is the only phase with gaps; they are listed in
`docs/ui/phase-6-report.md`.

## Commands and results

| Check | Command | Result |
| --- | --- | --- |
| Static analysis | `flutter analyze --no-pub` | **No issues found** |
| Full Flutter suite | `flutter test --no-pub` | **487 passing**, 0 failing, 12 skipped |
| Golden matrix | `flutter test --no-pub test/ux_matrix_test.dart` | 4 tests, 36 goldens (12 refreshed for UI-022) |
| A11y | `flutter test --no-pub test/a11y_test.dart` | 7 passing (48 px targets, 200 % text, RTL mirroring) |
| Version guard | `scripts/audit/check_versions.sh` | OK — app 1.0.9+109, engine 1.0.0 |
| Licence guard | `scripts/audit/check_license.sh` | OK |
| i18n guard | `scripts/audit/check_i18n.sh` | OK — 6 tests, `en`/`fa` complete |
| TODO guard | `scripts/audit/check_todos.sh` | OK |
| Docs guard | `scripts/audit/check_docs.sh` | OK — 0 problems |
| Contract guard | `scripts/audit/check_contract.sh` | OK — 107 responses, 0 violations |
| Artifacts guard | `scripts/audit/check_artifacts.sh` | OK (1.0.9) |
| Routes guard | `scripts/audit/check_routes.sh` | OK (quick) |
| Store capture | `INFINIT_CAPTURE=1 flutter test --no-pub test/store_screens_test.dart` | 11 tests, 14 raw PNGs |
| Store assets | `python3 scripts/common/make_store_assets.py` | 8 + 6 framed shots, icon, banner, 5 README images, contact sheet |

Test count did not drop: navigation, results, library, ambiguity, user-flow and
a11y tests were updated to the new drawer/palette paths rather than removed.
The ODE example chips went from 21 to 6, so the workbench golden shrank; no
test was skipped for it.

The 12 skipped tests are platform-gated (capture-only and desktop-keyboard
cases), not disabled failures.

## What the tests now assert

- No `NavigationBar` and no `nav-side` at any width; the drawer opens by
  hamburger, `Ctrl/⌘ B` and `Esc` closes it.
- The drawer carries Home, All modules, Study library, History, Search,
  Settings, About and the quick areas; module leaves are reachable from All
  modules and the command palette.
- All modules search filters, opens a module and shows its empty state.
- The header shows the current page name, the hamburger stays visible and the
  back arrow returns to the Lab. Home titles follow the locale font and
  direction (UI-022).
- History keeps recent/favourite remove and restore APIs.
- The Lab ask bar, areas, examples and "how to read a solution" are present in
  English and Persian.
- 48 px tap targets and no overflow at 200 % text on Lab, linear algebra and
  settings.
- Keypad tabs, Steps/Graph/Families, the numeric-only badge and the
  verification node.
- Matrix cells keep left-to-right order under RTL, and Tab/arrow traversal and
  block paste work (UI-019, UI-023).
- Every ink-palette symbol typesets; no parser error string is painted
  (UI-024).
- The board returns a `BoardCapture` and `ScanFlowPage` seeds the review with
  `initialReading`, so a corrected reading is not re-recognised (UI-021). The
  stale-reading branch is a code guard, not a dedicated test.

## Screenshot record

- `app/test/goldens/matrix/` — home, a workbench and settings at phone, tablet
  and desktop widths, light/dark, en/fa/de/ar (36 images).
- `docs/store/myket/screenshots/` — 8 Persian and 6 English store shots at
  1080 × 1920, plus `raw/` intermediates (ignored by Git).
- `docs/images/` — the five images the README shows.
- `docs/ui/screenshots/phase-8/contact-sheet.png` — the Persian set on one
  sheet.

## Known gaps (not verified, not claimed)

- Windows build and installer: no Windows host here; CI owns it (AN-021).
- Local RPM: `rpmbuild` is absent; CI owns it.
- No release artifact was rebuilt in this pass (owner's rule): the APK and
  installers on disk are still the 1.0.9 builds from before the UI edits.
- Real-device camera, handwriting and Myket panel sizes: the owner waived the
  panel check; the screenshots are rendered from the widget tree at device
  sizes, not photographed on a device.
- Settings grouping (plan §5.9), the desktop model manager (§5.10) and the
  error-message mapping (§5.12) remain as listed in the phase-6 report.

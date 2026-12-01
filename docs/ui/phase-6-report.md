# Phase 6 report — History, About and settings polish

Status: **partially done.** History, About and the version/licence rows are
done. The grouped settings rebuild and the Models screen did not change in this
pass.

## History (`app/lib/src/pages/history_page.dart`)

- Two tabs: recent problems and favourites.
- Search across the stored input and destination, area filter chips, and a
  destination label with the icon of the page that produced it.
- Row actions: open the problem again (seeds the workbench input), and delete.
- Delete is immediate with a SnackBar **Undo**, backed by
  `AppSettings.removeRecent` / `restoreRecent` and `removeFavorite` /
  `restoreFavorite`, so restoring keeps the original order and fields.
- Empty states explain how a problem gets here.
- The Lab "Continue" strip links to History with **See all**.

## About (`app/lib/src/pages/about_page.dart`)

- Version from `kAppVersion` (currently `1.0.9`), never a hand-typed string.
- App licence read from the repository `LICENSE`; the recognizer model licence
  read from its own licence file.
- Links to the project, the study library and Settings; offline note.

## Settings

- Existing page kept; no regrouping was required for this pass and no new
  options were invented.
- The quick-language chips remain removed from the settings header; language is
  chosen from the locale dropdown and the drawer footer.

## Not done

- The grouped Settings rebuild described in plan §5.9 and the desktop model
  manager screen (§5.10) were not reworked here.
- Error-message mapping (§5.12) was not swept.

## Verification

- History and About are covered indirectly by the widget suite (drawer
  destinations, header title) and directly by the library tests for the
  remove/restore API.
- `flutter analyze --no-pub` → no issues; full suite 475 passing.

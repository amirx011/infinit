# Phase 6 report — History, Settings, models and errors

Status: **done.** This pass finished the three items the previous report left
open: the grouped Settings page with a real licence list, the desktop model
manager, and the error/message mapping. History and About were already done and
are unchanged.

## Settings (§5.9)

`settings_page.dart` is a single page with ten groups — appearance, language,
typography, reading, solutions and graphs, workspace, data, recognition,
device, about — and an index strip that keeps the groups one tap apart. On a
wide window the index is a column; on a phone it scrolls horizontally.

- Appearance keeps theme, the six accent palettes, high contrast, reduced
  motion and the text-size choice.
- The About group reads the engine version from the loaded library, the app
  version from `kAppVersion`, and shows the stored-locally note.
- **Licences** now opens `LicencesPage` (`lib/src/pages/licenses_page.dart`)
  instead of Flutter's bare package list. It lists:
  - the application under Apache License 2.0, with the full text read from
    `assets/legal/LICENSE`;
  - both bundled fonts (Vazirmatn, Space Grotesk) under SIL OFL 1.1;
  - every entry in `kModelCatalog` with its licence, family, size and whether
    it is bundled or an optional install, plus the full text of a bundled
    model's licence;
  - the Flutter/Dart packages, via `showLicensePage` for readers who want the
    complete third-party list.
  An entry whose licence is empty or says "check the package licence" is shown
  as **Not stated** in the warning colour, not as a licence.

## Models (§5.10)

The manager was already listing the catalogue, measured accuracy, speed and
RAM. This pass added the parts the plan called for:

- **Licence gate.** Activating a package opens a dialog that names the model
  and its licence, and the action only runs after confirmation. An imported
  package with no readable licence gets the extra warning and is labelled
  **Licence not verified** on its card and in the model field.
- **Disk use.** The page sums the installed packages and shows
  "N packages on disk · X MB" under the subtitle.
- **Fail safe.** A failed action still shows the repository's specific reason,
  and the banner now says that the built-in template scanner stays active
  instead of leaving the reader to guess what is reading their ink.
- Android remains information-only: Settings shows the built-in scanner and
  says the manager is a desktop screen, and the manager is only pushed on Linux
  and Windows.
- Import stays local (choose a folder); the app still opens no network
  connection. A URL import was deliberately not added because the product is
  offline by design, and the plan allows local import to cover the case.

## Errors and messages (§5.12)

The UI has never shown a raw engine code; `error.<code>` keys cover 155 codes,
including all `ode.*` families. Two additions finish the plan:

- `ode.f16` now expands **What we tried** under the error banner: the
  first-order forms the engine checked (separable, exact, linear, Bernoulli,
  homogeneous, Riccati, Clairaut, Lagrange, linear substitution) as badges.
- `ode.f14` expands the supported higher-order forms (constant coefficients,
  direct integration, reduction with x or y missing).
- The f16/f14 sentences already name the forms; the card repeats them in a
  scannable list without repeating solved-family data.
- `unknown_function`, the depth limit (`too_complex`), exact-integral
  (`closed_form = false`) and the RK4-only result already had their sentences
  and keep the one primary action, **Edit input**.

## Tests

| Test file | What it pins |
|---|---|
| `test/model_manager_test.dart` | licence dialog content, cancel leaves the active model alone, disk-use line, unverified label |
| `test/licenses_page_test.dart` | app licence, both fonts, catalogue models, bundled badge, Persian layout |
| `test/m1_errors_test.dart` | f16 renders the error and expands the tried forms |

## Verification

- `flutter analyze --no-pub` → no issues.
- `flutter test --no-pub` → **492 passing**, 12 skipped.
- `scripts/audit/check_i18n.sh` → 6 passing; the 22 new keys are in `en.json`
  and `fa.json` and documented in `reports/i18n_gaps.md`.
- `scripts/audit/check_docs.sh` → OK.

# i18n policy

infinit ships six interface languages today: `en`, `fa`, `de`, `es`, `fr`, `ru`.
English (`en.json`) is the only source of truth for keys and prose; every other
catalogue is a peer file with the same key set and placeholders. The app stays
offline: translation tooling runs at development time only.

## Files

- `app/assets/i18n/locales.json` — the language manifest. It owns the default
  language and each locale's metadata (`code`, `english`, `native`, `rtl`,
  `order`, `status`). `status` is `shipping` or `draft`.
- `app/assets/i18n/<code>.json` — flat dotted-key catalogues (`ui.solve`).
  Metadata keys (`__meta.*`) remain for compatibility and are mirrored by the
  manifest; the manifest decides which languages load and appear in the UI.
- `app/lib/src/shared/i18n/i18n_keys.g.dart` — generated Dart constants from
  `en.json`. Never edit it by hand; `flutter analyze` catches a misspelled
  constant before runtime.

## Status rules

- **shipping** languages are visible in Settings and loaded into the app. All
  six current languages are `shipping`; none may be hidden or removed.
- Every shipping catalogue has every key. Identical placeholders, formulas and
  message templates are required; empty values, extra keys, placeholder drift,
  formula drift and English sentences in non-English catalogues fail the guard
  and `report.py --check`.
- **draft** languages are for future work. A draft file may be incomplete and
  is never loaded into the UI or listed in Settings. It does not weaken the
  shipping guard.
- Promoting a draft to `shipping` requires 100% key coverage, matching
  placeholders, human review (no machine-only English copies) and a font/RTL QA
  pass. Validation happens on the catalogue data, not on hardcoded test lists.
- Machine translation is allowed only in staging (`*.suggested.json`) or draft
  files; it is never written directly to a shipping catalogue without human
  review.
- Zero-debt gate: every shipping catalogue has every key, placeholders match,
  no empty values and no English sentences in non-English values (proper names
  and same-spelling single-word labels are not prose).

## Adding or changing a key

1. Add or update the key in `en.json`.
2. Translate it into all six shipping catalogues in the same change.
3. Run `python3 scripts/i18n/gen_keys.py` and commit the regenerated
   `i18n_keys.g.dart`.
4. Use `I18nKeys.<constant>` in Dart instead of a raw string key. Dynamic
   engine keys (`error.*`, `ui.type.*`, `step.*`, ...) still go through `L10n.t`
   as before; the L2 guard checks them against the catalogues.
5. Run `bash scripts/audit/check_i18n.sh` and the Flutter tests.

## Plurals and selects

Count-dependent strings use a small ICU-style subset formatted by `I18n` and
checked by the Python tooling (no `intl`, ARB or `gen_l10n` migration):

- `{count, plural, =0 {No items} one {{count} item} other {{count} items}}`
  supports `zero`, `one`, `two`, `few`, `many`, `other` and numeric `=N`
  branches; `other` is required and exact matches win first.
- Required locale categories: `ru` needs `one`, `few`, `many`, `other`; the
  other shipping locales need `one` and `other`. A translation must keep every
  plural/select expression the English source uses (extra plural branches for
  target-only agreement are allowed).
- `{kind, select, alpha {...} other {...}}` picks the named branch and falls
  back to `other`; translations keep every source selector.
- `report.py`, `fill.py` and the L1f guard validate syntax, locale categories
  and structure; the Dart runtime follows the same CLDR rules for `en`, `de`,
  `es`, `fr`, `fa` and `ru`.

## Adding a language (after this plan)

1. Run `python3 scripts/i18n/locale_tool.py add <code>`; it adds a `draft` manifest
   entry and writes `<code>.json` with `__meta` keys and empty values.
2. Draft translations in `<code>.suggested.json`; `fill.py` stages and validates
   them and `review.py` produces the owner review sheet.
3. Review the sheet by hand; record approval in the exported decisions file.
4. Check fonts/glyphs, RTL/LTR direction and text length in QA.
5. Switch `status` to `shipping`; the UI and guards pick it up from the
   manifest with no Dart/test list edits.

## Tooling

- `python3 scripts/i18n/gen_keys.py` — regenerate key constants;
  `--check` is the CI freshness gate.
- `python3 scripts/i18n/report.py` — write `reports/i18n.json` with coverage,
  missing/extra keys, placeholders, formulas, message templates, English
  sentences and unused keys. `--check` fails on any shipping debt.
- `python3 scripts/i18n/fill.py` — write reviewable worklists/staging under
  `reports/i18n/suggested/<code>.suggested.json`; validates supplied
  translations (`--input file.json` or `--input -`) for placeholders, formulas
  and plural/select templates. It refuses to write under `app/assets/`.
- `python3 scripts/i18n/review.py` — write an offline review kit under
  `reports/i18n/review/` (`review.html`, `review.tsv`, `review.json`) with the
  English source, translation, Persian `fa` reference, optional
  `--backtranslations` text and automated checks. The HTML page filters rows and
  exports decisions as JSON/TSV without a network connection.
- `python3 scripts/i18n/locale_tool.py add <code>` — add a `draft` locale entry and
  skeleton catalogue.
- Review workflow: assistant drafts/reviews first, owner reviews the sheet
  second, then merge reviewed values into the shipping catalogue and regenerate
  `reports/i18n.json`. Never promote machine-only output.
- `python3 -m pytest python/tests/test_i18n_guard.py
  python/tests/test_i18n_tools.py -q` — L0 language-leak scan, L1
  parity/placeholders/metadata/manifest checks, L1b–e English-sentence guards,
  L1f plural/select template checks, L2 used-key/generated-key checks, L3
  Python scan, and tool tests.
- `bash scripts/audit/check_i18n.sh` — codegen freshness, `report.py --check`
  and both Python test files.
- Generated reports and staging files live under git-ignored `reports/`.

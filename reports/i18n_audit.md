# Localisation audit

> **Update (2026-12-06).** The app now ships six catalogues: `en`, `fa`, `de`,
> `es`, `fr` and `ru`. The Arabic, Hindi, Japanese, Portuguese, Turkish and
> Chinese catalogues were removed. The measurements below are the historical
> 30 November snapshot and still list the removed files; current key and gap
> counts are in `reports/i18n_gaps.md`.

Phase 4 of `ANOMALY_AUDIT_PLAN.md`. Measured on 30 November 2026 from the
shipped catalogues and the real native engine; every number below comes from a
script that can be re-run.

## 1. Method

- **Catalogue comparison:** `python/tests/test_i18n_guard.py` (extended in this
  phase) reads all twelve `app/assets/i18n/*.json` files, with `en.json` as the
  source, and checks missing keys against the explicit list in
  `reports/i18n_gaps.md`, empty values, placeholder parity, Persian letters in
  the English catalogue, and the count of English sentences left in a
  translated catalogue (`i18n_english_fallback_baseline.txt`).
- **Engine language parity:** `app/tool/i18n_engine_audit_test.dart` sends every
  case twice, once with `"lang":"en"` and once with `"lang":"fa"`, and compares
  the result, method, step count and error code. It also resolves every step
  and check key in `fa.json` and fails when the English sentence is prose but
  the Persian one is not Persian. Run from `app/`:
  `flutter test tool/i18n_engine_audit_test.dart`; it writes
  `reports/i18n_engine.json`.
- **Error messages:** the same tool sends nine invalid requests in both
  languages and writes `reports/i18n_errors.json`.

## 2. Catalogue comparison

| Language | Keys | Missing | Empty | Placeholder mismatch | English sentences |
| --- | ---: | ---: | ---: | ---: | ---: |
| `en` source | 4,229 | 0 | 0 | 0 | — |
| `fa` | 4,229 | 0 | 0 | 0 | 3 (proper nouns) |
| `ar` | 4,080 | 149 | 0 | 0 | 2,532 |
| `de` | 4,080 | 149 | 0 | 0 | 2,569 |
| `es` | 4,080 | 149 | 0 | 0 | 2,543 |
| `fr` | 4,080 | 149 | 0 | 0 | 2,572 |
| `hi` | 4,080 | 149 | 0 | 0 | 2,532 |
| `ja` | 4,080 | 149 | 0 | 0 | 2,532 |
| `pt` | 4,080 | 149 | 0 | 0 | 2,540 |
| `ru` | 4,080 | 149 | 0 | 0 | 2,531 |
| `tr` | 4,080 | 149 | 0 | 0 | 2,540 |
| `zh` | 4,080 | 149 | 0 | 0 | 2,533 |

- **Missing keys:** the same 149 keys in all ten non-base catalogues, exactly the
  list in `reports/i18n_gaps.md`; the app falls back to English. The parity test
  fails in both directions, so the list cannot drift.
- **Empty values:** none in any catalogue.
- **Placeholders:** after stripping `$...$` mathematics and `^{...}`/`_{...}`
  scripts, every translated key has exactly the source placeholders. The two
  apparent mismatches found by the old guard were LaTeX braces
  (`f^{(n+1)}`, `\text{outer}`), not translation placeholders.
- **Persian:** complete; the only values identical to English are the proper
  nouns `LaTeX`, `Otsu` and `Sauvola`.
- **English:** contains no Persian prose. `ui.persian_digits_subtitle` quotes
  the Persian digit set `۰۱۲۳۴۵۶۷۸۹` on purpose; the guard allows digits and
  forbids letters.
- **English prose still in the ten fallback catalogues:** 25,424 sentences.
  They are older curriculum, solver-step and check text, not the new UI. The
  breakdown is in `reports/i18n_gaps.md`; the count is now a shrink-only
  baseline, so a new untranslated string fails the build.

## 3. Engine parity, English against Persian

212 cases, 424 requests, **0 findings**:

| Kind | Cases |
| --- | ---: |
| Labelled ODE corpus (`testdata/corpus.json`) | 60 |
| Curriculum topics at their default field values | 98 |
| Readable `key = value` examples of those topics | 29 |
| Representative request for each remaining calculus mode | 25 |

For every case the result (`solution.plain`), method, step count and error code
are identical in both languages. No English error contains Persian; no Persian
error is English prose. Every `title_key` and `note_key` the engine emitted
resolves to a Persian sentence in `fa.json` whenever the English sentence is
prose, so a Persian reader never sees an English step.

The 29 parsed examples are the ones written as `key = value`; the remaining
example strings are human-readable summaries (`∫ x eˣ dx → integration by
parts`) and are not machine inputs. The default field values cover those
modules.

## 4. Error and validation messages

Nine invalid requests, **0 findings** (`reports/i18n_errors.json`): empty input,
unclosed group, missing right side, trailing operator, malformed LaTeX, unknown
topic, an invalid matrix entry, a non-numeric interval and an out-of-range
derivative order. Both languages return the same `error_code`, and the app
resolves `error.<code>` from the catalogue. The English response never contains
Persian.

One diagnostic is deliberately English in both languages: `mode:"latex"` (the
recogniser's converter) returns `malformed: unexpected token`. That text never
reaches the interface — the app shows `error.bad_latex` from the catalogue, and
the recogniser only uses the code to drop a candidate. Recorded as AN-010.

## 5. Findings

| ID | Finding | Status |
| --- | --- | --- |
| AN-008 | `reports/i18n_gaps.md` said every catalogue carried the same keys and only 40 strings were English; in fact 152 keys are absent and 25,424 older sentences are English. | Fixed: report rewritten with measured numbers; baseline file added. |
| AN-009 | The Python i18n guard treated `fa.json` as the source, so it failed on the accepted 152-key gap; it counted Persian test assertions as leaks; its allowlist path (`src/l10n.dart`) no longer matched (`app/lib/src/l10n.dart`). | Fixed: `en.json` is the source, documented gaps are allowed, empty/placeholder/prose checks added, tests and tools excluded from the leak scan. |
| AN-010 | The LaTeX converter's raw diagnostic is English in Persian mode. | Open by design: internal only; the UI localises by code. Documented. |

## 6. Reproduction

```sh
cd python && python3 -m pytest tests/test_i18n_guard.py -q
cd app && flutter test test/i18n_parity_test.dart
cd app && flutter test tool/i18n_engine_audit_test.dart
```

The catalogue guard is cheap and runs in the normal suite; the engine audit
takes about a second and is opt-in (it writes into `reports/`).

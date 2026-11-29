# Translation gaps

Every catalogue (`app/assets/i18n/*.json`) carries the same keys, so the app
never shows a raw key. This file records the keys whose *value* is still
English in a non-English catalogue; a native speaker should replace them.

Generated after the error-code sweep of phases 2 and 3, which added 40 keys
(36 engine failure codes, `error.bad_profile`, `check.non_hyperbolic_equilibria_are_flagged`,
`step.title.bertrand_series`, `step.note.bertrand_series`) and corrected two
outdated linalg messages.

## Fully translated

- `en.json` — source language.
- `fa.json` — Persian, written register, checked by the L0/L1 guard.

## English fallback (needs translation)

The following catalogues are translated for the older keys but carry English
for the 40 keys added in this sweep (`error.bad_arguments` …
`check.non_hyperbolic_equilibria_are_flagged`) and for the two corrected
messages `error.linalg_too_large`, `error.linalg_fft_length`:

`ar`, `de`, `es`, `fr`, `hi`, `ja`, `pt`, `ru`, `tr`, `zh`.

That is 40 keys × 10 catalogues = 400 strings. They are user-facing only on an
engine error, and they are correct English, so nothing is broken; the gap is
purely one of language coverage.

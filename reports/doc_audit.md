# Documentation and contract audit (phase 5)

Measured on `feat/ui-redesign` after the variation-of-parameters fix.

## What was executed

| Check | Cases | Result |
|---|---|---|
| Documented JSON requests (`README.md`, `docs/*`) | 15 | 0 rejected, 0 contract violations |
| Sample equations in `docs/expressions.md` | 17 | all solve |
| Method/type claims (`docs/ode_method_selection.md`, `classification_order.md`) | 11 | all match |
| README claims (scanner, privacy) | 7 | all satisfied |
| README `## Limitations` probes | 5 | all behave as written |
| Stale-phrase scan over current docs | 48 | 0 hits |
| JSON response contract over `testdata/corpus.json` + `brief_cases.json` | 107 | 0 violations |

Reproduce:

```sh
python3 python/audit/check_docs.py
python3 python/audit/contract.py
```

`reports/doc_tests.json` holds the machine-readable doc-test result.

## Code and docs changed

- `core/src/ode.cpp`: the variation-of-parameters open-integral branch now
  accepts a residual that `simplify` cannot reduce but that is numerically zero
  at eight points. `y'' + y = 1/x`, `y'' + y = exp(x)/x` and `y'' + y = ln(x)`
  now return `variation_of_parameters` with `closed_form = false` and keep an
  exact `Integral(...)` node. Regression added in `core/test/test_ode_policy.cpp`.
- `core/src/api.cpp`: ODE answers now report the requested `variable` (AN-011).
- `docs/api.md`: response sample regenerated from the engine; `field` documented
  with its own envelope; error section rewritten around `error_code`; `Step`
  and `Check` document `title_key`/`note_key` and `detail_math`; `type_fa` /
  `type_en` marked deprecated.
- `README.md`: scanner paragraph replaced; `## Limitations` added; the RK4
  paragraph no longer claims a fallback for every failed equation.
- `docs/architecture.md`: scanner section now describes `libmathrecog` plus the
  classical correction bank, and both C APIs.
- `python/audit/contract.py`: required/optional response fields, ExView/Step/
  Check shapes, `closed_form` consistency, and the dedicated `field` schema.
- `python/audit/check_docs.py`: executes documented requests, sample equations,
  method claims, README claims and limitation probes.

## Not automated

- The shortened response sample is illustrative and is not replayed as a
  request; every real corpus response is validated instead.
- Historical `docs/store/` and `docs/scanner/` plans are excluded from the stale
  scan on purpose.
- Persian stale phrases are not in the Python guard because that directory is
  scanned for non-English prose; the English phrases are checked, and the
  Persian architecture paragraph was corrected by hand.

## Open finding

AN-014: no build script stages `libmathrecog` or a model directory into the
Linux bundle, Windows package or APK, so a released artifact cannot scan. The
README now says the recogniser is provisioned at build time. Release work is
deferred with B-001/B-002.

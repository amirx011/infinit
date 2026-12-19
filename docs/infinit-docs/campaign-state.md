# Campaign state, releases and measured baseline

Archived 2026-12-19 from `SKILL.md §10` to keep the skill under 1000 lines.
Historical snapshot; current numbers live in `docs/STATUS.md`.

Older campaign tables (405 checks, old classical-scanner 72-image scores, old
ctest 16/16 counts, etc.) were historical and have been removed to avoid stale
numbers. The durable current state:

- **Latest published release: `v1.1.6`** (tag on `341d8f0`, version
  `1.1.6+119`): 10 assets — Linux tarball, `.deb`, RPM, AppImage; universal,
  `arm64-v8a` and `x86_64` Android APKs; Windows Setup and portable zip;
  `SHA256SUMS`. `v1.1.5` is a tag without a published GitHub Release. A
  transient runner cancellation was rerun and passed.
- **MSVC portability (commit `5525e84`):** portable exact overflow wrappers and
  two-limb 128-bit discrete self-check helpers; `ctest` 277/277 normally and
  with `-DINFINIT_PORTABLE_OVERFLOW`.
- **Study library `site-v1.2.0`:** 55 articles, 4 MiB study-repo guard,
  staged asset 2,656,806 bytes (study repo commits `693f783`/`0ac5a49`).
- **Python oracle:** `statsmodels>=0.14` added to `python/requirements.txt`
  (`a29fffe`); CI regression tests require it.
- **Home notebook (commit `26dbf96`):** home opens on the embedded notebook,
  no ask bar; 48 dp cell controls, wrapped Variables/History, 18 regenerated
  home goldens. Latest local full `flutter test`: **792 passed** (Flutter
  3.50.0 with ONNX Runtime on `LD_LIBRARY_PATH`); `flutter analyze` has no
  errors/warnings.
- The 2026-11 app-wide audit (405 checks, 404 passed, 1 honest refusal) and
  old classical-scanner scores remain historical background only; never quote
  them as current scanner accuracy.

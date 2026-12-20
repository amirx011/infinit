# Permanent guards (phase 7)

Every script lives in `scripts/audit/` and is called from
`./scripts/common/run_tests.sh`. Cheap guards run on every suite; the two expensive
ones are opt-in.

| Guard | Runs | Catches |
|---|---|---|
| `check_versions.sh` | always | app version in `pubspec.yaml`, generated `app_version.dart`, release file-name examples, hard-coded Dart versions, engine version in CMake vs `api.cpp` |
| `check_license.sh` | always | `LICENSE`, README badge and section, bundled `app/assets/legal/LICENSE`, `NOTICE`, the registered licence in `main.dart`, and every component in `THIRD_PARTY_NOTICES.md` |
| `check_i18n.sh` | always | key parity against `en.json`, the documented 152-key gap, empty values, placeholders, leaks, frozen English-prose budget |
| `check_todos.sh` | always | new `TODO`/`FIXME`/`XXX` in `app/lib` or `core/src` |
| `check_docs.sh` | always | documented requests, sample equations, method claims, README claims, limitation probes, stale scanner phrases |
| `check_contract.sh` | always | required/optional fields, ExView/Step/Check shapes, error shape, `closed_form` consistency, the `field` envelope, over 107 corpus responses |
| `check_artifacts.sh` | always (warn), `--strict` in release | any existing `release/` artifact whose name does not carry the `pubspec.yaml` version |
| `check_routes.sh` | quick always, `--full` with `INFINIT_FULL_AUDIT=1` | the user-flow and 36-screen UX-matrix widget tests |
| `check_model_catalog.sh` | always | curated catalogue schema, pinned commit + SHA-256 + download URL, and the `kModelCatalog` Dart mirror lock-step (`verify_model_catalog.py --online` verifies against the Hugging Face API) |
| `fuzz_api.sh` | `INFINIT_FUZZ_SECONDS=N` | ASan/UBSan failures in the JSON ABI and parser |

## Deliberate limits

- `check_artifacts.sh` warns instead of failing on the owner's ignored
  `release/infinit-lab-1.0.6-android-fa.apk`; a normal test run must not be red
  because of a stale local build. Release CI calls it with `--strict`.
- `check_routes.sh` does not start Android, Windows or a browser; those targets
  have no build or device here (see `reports/platform_parity.md`).
- The fuzz driver is not part of the default suite because 30 minutes per run is
  too long for a commit check. It writes the current payload before each call
  and aborts that call after `--call-timeout` seconds, so a hang is one finding
  rather than a stalled session. The two measured sessions are
  `reports/fuzz_asan.log` (the hang that found BUG-023) and
  `reports/fuzz_asan_current.log` (the rebuilt library, same seed).

# Scripts

Every helper is grouped by the platform or the job it serves. All paths below
are run from the repository root.

| Folder | Purpose | Scripts |
|---|---|---|
| `common/` | Engine, tests, release metadata, assets, shared staging | `build_core.sh`, `run_tests.sh`, `run_corpus.sh`, `gen_app_version.sh`, `bump_version.py`, `fetch_onnxruntime.sh`, `fetch_scanner_model.sh`, `stage_scanner_model.sh`, `audit_higher_order.py`, `build_knowledge_index.py` |
| `linux/` | Linux desktop build, install, packaging | `build_linux.sh`, `setup_gtk_sysroot.sh`, `install_linux.sh`, `uninstall_linux.sh`, `package_linux.sh`, `package_deb.sh`, `package_rpm.sh`, `package_appimage.sh`, `infinit.desktop` |
| `android/` | Android native engine, APKs, signing | `build_android.sh`, `build_android_apks.sh`, `fetch_onnxruntime_android.sh`, `verify_apk_signature.sh` |
| `windows/` | Windows build and installer | `build_windows.ps1`, `build_windows.cmd`, `installer.iss` |
| `audit/` | Permanent guards called by `common/run_tests.sh` | `check_*.sh` (including `check_brand.sh`, `check_license.sh`, `check_i18n.sh`), `fuzz_api.sh`, `verify_model_catalog.py` |

The common commands are also exposed through the top-level `Makefile`
(`make core`, `make test`, `make harness`, `make linux`, `make android`,
`make install`, `make uninstall`).

The harness scripts under `scripts/` are the machine-readable entry point for
agents and CI:

| Script | What it checks | Report |
|---|---|---|
| `harness_i18n_guard.py` | L0 language leaks, stale allowlist entries and English sentences left in shipping catalogues (reuses `python/tests/test_i18n_guard.py`) | `reports/harness_i18n_report.json` |
| `harness_mathrecog_eval.py` | exact-match and average CER of the pinned formula readings in `testdata/mathrecog_eval.jsonl` against the recorded thresholds; regenerate the manifest from `scanner/tools/run_corpus.py --json-out` after a model/preprocessing change | `reports/harness_mathrecog_report.json` |
| `run_all_harnesses.py` | runs both Python harnesses plus the Flutter UX smoke tests (`ux_matrix_test.dart`, `narrow_layout_test.dart`, `a11y_test.dart`), then writes one verdict | `reports/harness_summary.json` |

All three use exit code `0` pass, `1` regression failure, `2` environment or
setup error, and write only into the git-ignored `reports/` directory.
`run_all_harnesses.py` records a suite that exits `2` (or a missing Flutter SDK)
as `SKIP`; use `--skip-ux` for a fast Python-only run or `--only <suite>` to
pick one.

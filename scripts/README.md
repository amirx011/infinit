# Scripts

Every helper is grouped by the platform or the job it serves. All paths below
are run from the repository root.

| Folder | Purpose | Scripts |
|---|---|---|
| `common/` | Engine, tests, journeys, release metadata, assets, shared staging | `build_core.sh`, `run_tests.sh`, `run_journeys.sh`, `run_corpus.sh`, `gen_app_version.sh`, `bump_version.py`, `fetch_onnxruntime.sh`, `fetch_scanner_model.sh`, `stage_scanner_model.sh`, `stage_study_site.sh`, `regenerate_github_images.sh`, `make_github_assets.py`, `make_store_assets.py`, `audit_higher_order.py` |
| `linux/` | Linux desktop build, install, packaging | `build_linux.sh`, `setup_gtk_sysroot.sh`, `install_linux.sh`, `uninstall_linux.sh`, `package_linux.sh`, `package_deb.sh`, `package_rpm.sh`, `package_appimage.sh`, `infinit.desktop` |
| `android/` | Android native engine, APKs, signing | `build_android.sh`, `build_android_apks.sh`, `build_android_fa.sh` (local, ignored), `fetch_onnxruntime_android.sh`, `verify_apk_signature.sh` |
| `windows/` | Windows build and installer | `build_windows.ps1`, `build_windows.cmd`, `installer.iss` |
| `audit/` | Permanent guards called by `common/run_tests.sh` | `check_*.sh` (including `check_brand.sh`, `check_license.sh`, `check_i18n.sh`), `fuzz_api.sh`, `verify_model_catalog.py` |

`build_android_fa.sh` is the Persian-default Myket build and stays untracked;
`.gitignore` keeps it local to this machine.

The common commands are also exposed through the top-level `Makefile`
(`make core`, `make test`, `make linux`, `make android`, `make install`,
`make uninstall`).

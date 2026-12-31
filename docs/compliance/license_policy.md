# License Compliance Policy & Specification

Durable engineering policy for third-party licensing, supply-chain pinning, packaging layout and SBOMs in `infinit` (Apache-2.0). It keeps shipped artifacts strictly Apache-2.0 compatible without brittle gates that break Flutter builds, fonts, Python test tooling, host OS packages or the on-demand LLM catalog. Repository rules are in `docs/skills/SKILL.md` (sections 0, 3.11, 11 and definition of done).

## 1. Four-Tier Compliance Scope

| Tier | Scope & examples | License policy | Supply-chain & packaging |
|---|---|---|---|
| **Tier 1: Shipped / linked** | `infinit` source, Flutter/Dart SDK & `app/pubspec.lock` packages, linked natives (`stb_image`, `stb_image_write`, `onnxruntime`, `llama.cpp`/`ggml`), `sqlite3_flutter_libs` (SQLite SPDX `blessing`), bundled fonts | **Strict allowlist** (§2) | Pinned versions + SHA-256 checksums; recorded in `THIRD_PARTY_NOTICES.md`, `app/assets/legal/NATIVE_NOTICES.txt`, `docs/compliance/licenses/`, shipped in Linux/Windows packages and release SBOM |
| **Tier 2: Dev, test, audit & CI tooling** | `python/requirements.txt` (`sympy`, `scipy`, `networkx`, `statsmodels`, `pytest`), GitHub Actions, audit scripts, SBOM/header CLI tools | **Permissive/OSS CLI** (never linked or copied into release artifacts; prefer Apache-2.0/MIT over GPL) | Actions pinned to 40-char commits; Python locked in `python/requirements.lock`; CLI tools pinned by version + SHA-256 |
| **Tier 3: Host / runner OS** | `apt` packages (`fonts-noto-core`), compilers, runner base image | **Out of allowlist scope** unless a file is copied into a release bundle | Inspect final bundles: no unintended GPL `.so` or asset in tar.gz/deb/rpm/AppImage/APK |
| **Tier 4: Dynamic model catalog** | `app/assets/assistant/model_catalog.json` and Dart mirror `kModelCatalog` (user-initiated Hugging Face downloads) | **Excluded from software allowlist**; rule-based transparency + denylist (§3) | Immutable 40-char HF `revision`, 64-char `sha256`, matching `download_url`, lock-step with Dart mirror via `verify_model_catalog.py` |

## 2. Tier 1 Allowlist & Rules

- **Code allowlist (one-way compatible with Apache-2.0, no copyleft):** `Apache-2.0`, `MIT`, `BSD-3-Clause`, `BSD-2-Clause`, `ISC`, `0BSD`, `Zlib`, `blessing` (public-domain dedication for bundled SQLite through `sqlite3_flutter_libs`). This covers Flutter/Dart SDK, `ffi`, `file_selector`, `crypto`, `webview_flutter`, `flutter_math_fork`, `image`, `cupertino_icons`, `sqlite3`, `sqlite3_flutter_libs`, transitive packages in `app/pubspec.lock`, `onnxruntime`, `llama.cpp`/`ggml` without per-package exemptions.
- **Bundled fonts (path-restricted):** `OFL-1.1` is allowed **exclusively** under `app/assets/fonts/**` (e.g. Vazirmatn, Space Grotesk). Its text lives in `docs/compliance/licenses/OFL-1.1.txt` and `app/assets/legal/OFL-1.1.txt`, ships in bundled `licenses/`, is referenced by `THIRD_PARTY_NOTICES.md` and is registered with Flutter's `LicenseRegistry`.
- **Dual-licensed `SPDX OR`:** allowed if at least one branch is in the allowlist. The selected branch MUST be recorded in `docs/compliance/third_party_manifest.json` and `NATIVE_NOTICES.txt`. `stb_image` v2.34 (`sha256 dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020`) and `stb_image_write` v1.19 (`5d89edc8bffd848f3e138b2a1dbec67aadbed591894bde16ade7c83dc233af9b`) select `MIT` from `MIT OR Unlicense`.
- **Hard fail:** `GPL-*`, `AGPL-*`, `LGPL-*`, `MPL-*`, non-commercial/proprietary terms and `NOASSERTION`/`UNKNOWN` are forbidden in Tier 1. Bundle steps copying system shared libraries (Linux AppImage) must verify no transitive GPL libraries (e.g. GPL-built FFmpeg) leak into the bundle.

## 3. Tier 4 Rule-Based Policy for the Dynamic Model Catalog

`infinit` never bundles or redistributes model weights; the catalog is a metadata index pointing to upstream Hugging Face files the user explicitly chooses to download.

1. **Zero hardcoded model exceptions:** individual model IDs or model-specific licenses are never hardcoded in this policy, `THIRD_PARTY_NOTICES.md` or the manifest.
2. **Schema & denylist (`scripts/audit/verify_model_catalog.py`):** every entry needs a non-empty `license`, immutable 40-char HF `revision`, 64-char `sha256`, matching `download_url`, and exact parity with `kModelCatalog` in `app/lib/src/features/assistant/catalog/model_catalog.dart`. Reject only invalid/non-distributable placeholders (`""`, `"UNKNOWN"`, `"TBD"`, `"All Rights Reserved"`).
3. **UI transparency:** standard permissive licenses (`Apache-2.0`, `MIT`, `BSD-3-Clause`) show their normal badge; attribution/custom open-weight licenses (`CC-BY-4.0`, `Gemma`, `NVIDIA Nemotron Open Model License`, `OpenMDW-1.1` or future family licenses) automatically surface their license name and upstream terms link in Model Manager before download.
4. **Promotion:** if any model weight is ever embedded in an installer or APK, it leaves Tier 4 and becomes subject to Tier 1.

## 4. Approved Compliance Tooling (Copyleft-Free CI)

Never introduce GPL compliance tools (e.g. `reuse`, `GPL-3.0-or-later`) into the repo or CI. Use Apache-2.0/permissive tooling plus a standard-library-only in-repo evaluator:

- **Syft** `1.58.0` (`Apache-2.0`, sha256 `8bf6b1b9f1cd0b9eaca595f8f4b45f5d2815850a5b0f78d31fac0023772d24e8`) — SPDX/CycloneDX SBOM generation in `scripts/audit/generate_sbom.sh`.
- **appimagetool** `1.9.1` (`MIT`, sha256 `ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0`) — Linux AppImage packaging in `scripts/linux/package_appimage.sh`.
- **google-benchmark** `1.10.0` (`Apache-2.0`, commit `44fe2bc08fd94dc07c531b8aa8c839e49f1314fc`, sha256 `3cb3aad265e0e57edde2ee1cf1581af40012bc8e543fc291029e348d7ad60d3b`) — runtime performance measurement only, fetched by `scripts/audit/fetch_benchmark.sh`.
- **License policy gate:** `scripts/audit/check_license_policy.py` (stdlib only), invoked by `scripts/audit/check_license.sh`. Evaluates Tier 1–4 rules against the manifest, `app/pubspec.lock`, `model_catalog.json` and optional Syft JSON; normalizes Python names per PEP 503; `--sbom-scope source` is the strict default, `--sbom-scope artifacts` validates built archives while still rejecting copyleft and misplaced `OFL-1.1`.
- **Optional source headers:** `google/addlicense` or `apache/skywalking-eyes` (`license-eye`), both `Apache-2.0`.

## 5. Declarative Metadata (No Status/Roadmap Files)

Do not commit periodic audit logs, status files, roadmaps or handoff documents. Maintain one version-controlled `docs/compliance/third_party_manifest.json` recording the Tier 1 allowlist, font path scope, dual-license selections, native pins (`llama.cpp` tag + SHA-256 + local-cache commit, ONNX Runtime version + platform SHA-256s), scanner weight checksums and schema version. Update it only when a Tier 1 dependency or pin changes, never when adding/updating Tier 4 models.

## 6. Implemented Compliance Controls

### 6.1 Manifest, allowlist and notices
- `docs/compliance/third_party_manifest.json` is the source of truth; `THIRD_PARTY_NOTICES.md` lists `sqlite3`, `sqlite3_flutter_libs`, Vazirmatn, Space Grotesk and all other bundled components. Dual-selected `stb_*` entries record `MIT`. `OFL-1.1` stays confined to `app/assets/fonts/**` and is registered in `LicenseRegistry`.

### 6.2 Supply-chain pins and checksums
- GitHub Actions in `.github/workflows/` use 40-char commit SHAs checked against the manifest; Python deps are locked with `--require-hashes` in `python/requirements.lock`. Flutter is pinned to `3.47.8` / Dart `^3.13.7`; `app/android/gradle/wrapper/gradle-wrapper.properties` pins `gradle-9.3.1-all.zip` (`distributionSha256Sum=17f277867f6914d61b1aa02efab1ba7bb439ad652ca485cd8ca6842fccec6e43`).
- **ONNX Runtime `1.32.0`:** Linux x64 `bb169b7e374731730d2ae406fb39de7be4b315f413a9132efe896261c31bb503` in `scripts/common/fetch_onnxruntime.sh` (no unverified fallback); Android AAR `8e8dbb412ed4939675a157702f0c1e3621b436a645af7f7244536ac20bfad628` in `scripts/android/fetch_onnxruntime_android.sh`; Windows x64 zip `aaa1d04fcf86bd31e84b90bc0cbde80e632bd0720dcc5d8ba05c4fe45c09d127` in `scripts/windows/build_windows.ps1` (no NuGet fallback). `check_license_policy.py` locks each checksum to its fetch script.
- **llama.cpp / ggml `v1.2.0`:** sha256 `37b7738ab4410424bc0534720c39b9cfd0157f2ee99f971b2428f512c386f895`, commit/local cache `7b923e60af99239b876f33c192b736623ab573cf` (`third_party/llama.cpp`); `assistant/CMakeLists.txt` fetches or uses that verified cache.
- **Scanner weights (`scanner-model-v2-int8`):** `encoder_model.onnx` `bc981519ead2f17d9fac2b001cf525928f58fe86ba423dc607cfa068df9540d5`, `decoder_model.onnx` `5dabf5feb176279b68839ab21988cd9919aa3ea9281e2764765f494d2e8e1868`, `vocab.txt` `aa4f0f8d239b239f2f4119ac71c0d5974a569e44d412ac97fad247a1e08358e4`; `scripts/common/fetch_scanner_model.sh` verifies all three on the release-asset path and the local-quantizer fallback.
- `check_license_policy.py` also checks each CLI version/SHA-256 pair against its generator script and validates pinned fonts, dual-license files, workflow SHAs and Python lock hashes.

### 6.3 SBOM generation and scopes
- `scripts/audit/generate_sbom.sh` emits SPDX and/or CycloneDX JSON, verifying Syft version and archive SHA-256 first. Source scans (`--target .` or repo root) exclude `./dist/**` and `./release/**` so ignored build outputs never pollute the source SBOM.
- `check_license_policy.py --sbom-scope source` (default) is strict for repo/CI scans. `artifacts` is for built archives under `dist/`: unasserted binary, APK and JAR entries may be skipped, but every reported license is evaluated and copyleft or misplaced `OFL-1.1` stays a hard failure.
- Release `publish` validates the source-tree SBOM with `--sbom-scope source` before `actions/download-artifact` stages artifacts into `dist/`, then generates/validates artifact SBOMs with `--sbom-scope artifacts` and attaches them with `THIRD_PARTY_NOTICES.md`.

### 6.4 Packaging and legal layout
- Canonical texts: `docs/compliance/licenses/{Apache-2.0,MIT,BSD-3-Clause,OFL-1.1}.txt`.
- **Linux:** packages ship `LICENSE`, `NOTICE`, `THIRD_PARTY_NOTICES.md` and `licenses/` under standard documentation/license directories, remove duplicate copies from `/usr/lib/infinit/`, and build the release tarball in a temporary staging directory without mutating the build bundle.
- **Android:** APK bundles `LICENSE`, `NATIVE_NOTICES.txt` and `OFL-1.1.txt` under `assets/flutter_assets/assets/legal/`.
- **Windows:** builds stage `LICENSE`, `NOTICE`, `THIRD_PARTY_NOTICES.md` and `licenses/` into the portable bundle; `scripts/windows/installer.iss` sets `LicenseFile` to `docs/compliance/licenses/Apache-2.0.txt`; release rejects a bundle missing any legal file; `SHA256SUMS-windows` covers both `Setup.exe` and `infinit-windows-portable.zip`.

### 6.5 Guards and tests
- `scripts/audit/check_license.sh` runs the policy evaluator and checks `THIRD_PARTY_NOTICES.md`/`NATIVE_NOTICES.txt` name every bundled component (including `sqlite3`, `sqlite3_flutter_libs`, Vazirmatn, Space Grotesk, stb_image, ONNX Runtime, llama.cpp, ggml).
- `scripts/audit/check_packaging.sh` verifies bundle/package legal layout, shared-library boundaries, Android ABI libraries and the APK `OFL-1.1.txt` asset.
- `scripts/audit/check_model_catalog.sh` / `verify_model_catalog.py` enforce Tier 4 rules; `python/tests/test_license_policy.py` covers manifest schema, policy evaluator, PEP 503 normalization, source vs artifact SBOM scopes, ONNX checksum pins and CLI pins.
- Verification commands:
  `bash scripts/audit/check_license.sh`; `bash scripts/audit/check_packaging.sh`; `bash scripts/audit/check_model_catalog.sh`; `bash scripts/audit/check_docs.sh`; `(cd python && python3 -m pytest -q tests/test_license_policy.py tests/test_verify_model_catalog.py)`.

## 7. Verification Checklist (Definition of Done)

Before merging any compliance/supply-chain change:
- `bash scripts/audit/check_license.sh` passes.
- `bash scripts/audit/check_model_catalog.sh` passes, including a simulated new open-weight model entry.
- All audit guards in `scripts/common/run_tests.sh` pass.
- `cd python && python3 -m pytest -q` passes, including policy unit tests.
- `cd app && flutter analyze --no-fatal-infos && flutter test` pass if UI or `model_catalog.dart` changed.
- No status, roadmap or handoff files are tracked in Git, and `docs/skills/SKILL.md` reflects the updated contract.

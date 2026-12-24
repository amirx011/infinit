# License Compliance Policy & Implementation Specification

This document is the durable engineering policy for third-party licensing,
supply-chain pinning, packaging layout, and SBOM generation in `infinit`.
It is designed to keep `infinit` (Apache-2.0) legally compliant and protected
against overly rigid license gates that break Flutter builds, fonts, Python
test tooling, host OS packages, or frequently updated on-demand LLM catalogs.

Repository rules referenced here:
- `AGENTS.md` (no status/roadmap/handoff files in Git; owner approval before
  downloads/uploads or release builds).
- `docs/infinit-skill/SKILL.md` (`§0`, `§0.1`, `§0.2`, `§3.11`, `§11`).

---

## 1. Four-Tier Compliance Scope

To prevent false CI failures while keeping shipped artifacts strictly
Apache-2.0 compatible, every dependency and external resource falls into one
of four mutually exclusive tiers.

| Tier | Scope & Examples | License Policy | Supply-Chain & Packaging Rules |
|---|---|---|---|
| **Tier 1: Shipped / Linked Software & Assets** | `infinit` source, Flutter/Dart SDK & transitive packages in `app/pubspec.lock`, linked native libs (`stb_image`, `stb_image_write`, `onnxruntime`, `llama.cpp`/`ggml`, optional `OpenCV`), `sqlite3_flutter_libs` (bundled SQLite with SPDX `blessing`), bundled fonts (`app/assets/fonts/**`) | **Strict Allowlist** (see §2) | Pinned versions + SHA-256 checksums, listed in `THIRD_PARTY_NOTICES.md`, `app/assets/legal/NATIVE_NOTICES.txt`, `licenses/`, shipped in Linux and Windows packages/installers, and in the release SBOM |
| **Tier 2: Dev, Test, Audit & CI Tooling (Non-Shipped)** | `python/requirements.txt` (`sympy`, `scipy`, `networkx`, `statsmodels`, `pytest`), GitHub Actions, audit scripts, SBOM/header CLI tools | **Permissive/OSS CLI** (never linked or copied into release artifacts; prefer `Apache-2.0`/`MIT` tools over GPL) | Actions pinned to 40-char commit SHAs; Python locked in `python/requirements.lock`; CLI tools version+SHA256 pinned |
| **Tier 3: Host / Runner OS Environment** | `apt` packages (`libopencv-dev`, `fonts-noto-core`), system compilers, GitHub runner base image | **Out of Allowlist Scope** unless a file is copied into a release bundle | Final bundle inspection only (verify no unintended GPL `.so` or asset was copied into tar.gz/deb/rpm/AppImage/APK) |
| **Tier 4: Dynamic On-Demand Model Catalog** | `app/assets/assistant/model_catalog.json` and Dart mirror `kModelCatalog` (user-initiated downloads from Hugging Face) | **Excluded from Software Allowlist**; governed by **Rule-Based Transparency & Denylist** (see §3) | Immutable 40-char HF `revision`, 64-char `sha256`, matching `download_url`, and Dart mirror lock-step via `verify_model_catalog.py` |

---

## 2. Tier 1 Allowlist & Dual-License Rules

### 2.1 Code & Linked Libraries
The following OSI-approved permissive SPDX identifiers are allowed for Tier 1
code and transitive dependencies (all are one-way compatible with Apache-2.0
and carry no copyleft obligations):
- `Apache-2.0`
- `MIT`
- `BSD-3-Clause`
- `BSD-2-Clause`
- `ISC`
- `0BSD`
- `Zlib`
- `blessing` (public-domain dedication used by the bundled SQLite native
  library shipped through `sqlite3_flutter_libs`)

This natively covers Flutter SDK, Dart SDK, `ffi`, `file_selector`, `crypto`,
`webview_flutter`, `flutter_math_fork`, `image`, `cupertino_icons`, `sqlite3`,
`sqlite3_flutter_libs`, transitive packages in `app/pubspec.lock`,
`onnxruntime`, `llama.cpp`/`ggml`, and optional `OpenCV` without brittle
per-package exemptions.

### 2.2 Bundled Fonts (Path-Restricted)
- `OFL-1.1` is allowed **exclusively** for font files under
  `app/assets/fonts/**` (e.g., Vazirmatn, Space Grotesk).
- Font license text must be included in the bundled `licenses/` directory and
  referenced in `THIRD_PARTY_NOTICES.md`.

### 2.3 Dual-Licensed Components (`SPDX OR` Expressions)
- When an upstream component offers a disjunctive license (`A OR B`, such as
  `MIT OR Unlicense` for `stb_image` and `stb_image_write`), the dependency is
  **allowed** if at least one branch is in the Tier 1 Allowlist.
- The selected branch (for `stb_image`/`stb_image_write`: `MIT`) MUST be
  explicitly recorded in `docs/compliance/third_party_manifest.json` and
  `app/assets/legal/NATIVE_NOTICES.txt` so automated gates never flag it as
  ambiguous.

### 2.4 Copyleft & Unknown Licenses (Hard Fail in Tier 1)
- Strong and weak copyleft licenses (`GPL-*`, `AGPL-*`, `LGPL-*`, `MPL-*`),
  non-commercial/proprietary licenses, and `NOASSERTION`/`UNKNOWN` licenses
  are **forbidden** in Tier 1 shipped artifacts.
- Any bundle step that copies system shared libraries (especially Linux
  `AppImage` or optional `OpenCV` builds) must be verified to ensure no
  transitive GPL libraries (e.g., GPL-built FFmpeg) leak into the bundle.

---

## 3. Tier 4 Rule-Based Policy for the Dynamic Model Catalog

`app/assets/assistant/model_catalog.json` is expected to change frequently as
newer and stronger open-weight models are released. `infinit` does **not**
bundle or redistribute model weights; it ships only a metadata index pointing
to upstream Hugging Face files that the user explicitly chooses to download.

To guarantee that routine catalog updates never require policy edits or cause
false license-gate failures:

1. **Zero Hardcoded Model Exceptions:** Individual model IDs or model-specific
   licenses are never hardcoded in this policy, `THIRD_PARTY_NOTICES.md`, or
   `docs/compliance/third_party_manifest.json`.
2. **Schema & Denylist Enforcement (`scripts/audit/verify_model_catalog.py`):**
   - Every entry MUST carry a non-empty `license` string, immutable 40-char
     Hugging Face `revision`, 64-char `sha256`, matching `download_url`, and
     exact parity with `kModelCatalog` in
     `app/lib/src/features/assistant/catalog/model_catalog.dart`.
   - Reject only invalid or non-distributable placeholder values via a small
     denylist (`""`, `"UNKNOWN"`, `"TBD"`, `"All Rights Reserved"`).
3. **Automatic UI Transparency:**
   - Standard permissive model licenses (`Apache-2.0`, `MIT`, `BSD-3-Clause`)
     display their license badge normally.
   - Attribution or custom open-weight licenses (such as `CC-BY-4.0`, `Gemma`,
     `NVIDIA Nemotron Open Model License`, `OpenMDW-1.1`, or future model
     family licenses) are automatically surfaced in the Model Manager UI with
     their license name and upstream terms link before the user starts a
     download.
4. **Rule if a Model Is Ever Bundled:** If any model weight is ever embedded
   inside an installer or APK, it leaves Tier 4 and becomes subject to Tier 1.

---

## 4. Approved Compliance Tooling (Copyleft-Free CI)

Do **not** introduce GPL-licensed compliance tools (such as `reuse`, which is
`GPL-3.0-or-later`) into the repository or CI. Use Apache-2.0 tooling paired
with a small in-repo Python policy evaluator:

- **SBOM Generation (SPDX & CycloneDX):** `Syft` (`Apache-2.0`), pinned by
  exact release version and SHA-256 checksum.
- **Linux AppImage Packaging:** `appimagetool` (`MIT`), pinned to `1.9.1` by
  version and SHA-256 checksum in `scripts/linux/package_appimage.sh` and
  `docs/compliance/third_party_manifest.json`.
- **License Policy Gate:** In-repo Python script
  `scripts/audit/check_license_policy.py` (standard library only, zero extra
  dependencies), invoked from `scripts/audit/check_license.sh`. Evaluates
  Tier 1–4 rules against `docs/compliance/third_party_manifest.json`,
  `app/pubspec.lock`, `model_catalog.json`, and (in CI/release) Syft JSON.
  Python lock names are normalized per PEP 503; `--sbom-scope source` is the
  strict default, while `--sbom-scope artifacts` validates built release
  archives while still rejecting copyleft and misplaced `OFL-1.1`.
- **Optional Source Header Check:** `google/addlicense` or
  `apache/skywalking-eyes` (`license-eye`) — both `Apache-2.0`.

---

## 5. Declarative Compliance Metadata (No Status/Roadmap Files)

Per `AGENTS.md` and `SKILL.md §0.1`, do not store periodic audit logs, status
files, or handoff documents in Git. Instead, maintain one version-controlled
declarative manifest:

- **`docs/compliance/third_party_manifest.json`**
  - Records Tier 1 allowlist, font path scope, dual-license selections (e.g.,
    `stb_image` -> `MIT`), native pinned sources (`llama.cpp` tag + SHA-256 +
    local cache commit expectation, `onnxruntime` version + platform SHA-256s),
    and the schema version.
  - Updated only when an actual Tier 1 dependency or pinned version changes
    (never when adding/updating Tier 4 models).

---

## 6. Implemented Compliance Controls

These controls are enforced by repository scripts and CI; no status or roadmap
files are tracked.

### 6.1 Manifest, Allowlist and Notices
- `docs/compliance/third_party_manifest.json` records the Tier 1 allowlist,
  including the public-domain SPDX identifier `blessing` for the SQLite native
  library shipped through `sqlite3_flutter_libs`; `THIRD_PARTY_NOTICES.md`
  lists `sqlite3`, `sqlite3_flutter_libs`, Vazirmatn, Space Grotesk, and the
  remaining bundled components.
- Dual-licensed `stb_image`/`stb_image_write` record `MIT` as the selected
  branch. `OFL-1.1` is confined to `app/assets/fonts/**`, its text is in
  `licenses/OFL-1.1.txt` and `app/assets/legal/OFL-1.1.txt`, and it is
  registered in Flutter's `LicenseRegistry`.

### 6.2 Supply-Chain Pinning and Checksum Verification
- GitHub Actions in `.github/workflows/` are pinned to 40-character commit
  SHAs and checked against the manifest; Python test/build dependencies are
  locked in `python/requirements.lock` and installed with `--require-hashes`.
- ONNX Runtime `1.32.0` checksums are recorded in the manifest and verified by
  each fetch path before extraction:
  - Linux x64 tarball: `scripts/common/fetch_onnxruntime.sh` (no unverified
    fallback).
  - Android AAR: `scripts/android/fetch_onnxruntime_android.sh`.
  - Windows x64 zip: `scripts/windows/build_windows.ps1` checks
    `aaa1d04fcf86bd31e84b90bc0cbde80e632bd0720dcc5d8ba05c4fe45c09d127`
    and refuses any mismatched archive without a NuGet fallback.
- `scripts/common/fetch_scanner_model.sh` verifies the encoder, decoder, and
  `vocab.txt` SHA-256 checksums on both the release-asset path and the local
  quantizer fallback.
- `app/android/gradle/wrapper/gradle-wrapper.properties` pins
  `distributionSha256Sum` for `gradle-9.3.1-all.zip`.
- Pinned compliance tooling in `approved_compliance_cli`:
  - `Syft` `1.58.0` (`Apache-2.0`) in `scripts/audit/generate_sbom.sh`.
  - `appimagetool` `1.9.1` (`MIT`, SHA-256
    `ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0`) in
    `scripts/linux/package_appimage.sh`.
- `check_license_policy.py` locks each ONNX checksum to its fetch script and
  each CLI version/SHA-256 pair to its generator script.

### 6.3 SBOM Generation and Scopes
- `scripts/audit/generate_sbom.sh` produces SPDX JSON and/or CycloneDX JSON with
  pinned Syft and verifies its version and archive SHA-256 first. Source-tree
  scans (`--target .` or the repository root) exclude `./dist/**` and
  `./release/**` so git-ignored build outputs never pollute the source SBOM.
- `scripts/audit/check_license_policy.py` normalizes Python distribution names
  per PEP 503 and accepts `--sbom-scope {source,artifacts}` (default `source`):
  - `source` is strict for repository scans and CI.
  - `artifacts` is for the built archives under `dist/`: unasserted binary,
    APK, and JAR entries may be skipped, but any reported license is still
    evaluated, and copyleft or misplaced `OFL-1.1` remains a hard failure.
- The release `publish` job validates the source-tree SBOM with
  `--sbom-scope source` before `actions/download-artifact` stages the release
  artifacts into `dist/`, then generates and validates the artifact SBOMs with
  `--sbom-scope artifacts` and attaches them with `THIRD_PARTY_NOTICES.md`.

### 6.4 Packaging and Legal Layout
- Canonical license texts live in `licenses/` (`Apache-2.0.txt`, `MIT.txt`,
  `BSD-3-Clause.txt`, `OFL-1.1.txt`).
- Linux packages ship `LICENSE`, `NOTICE`, `THIRD_PARTY_NOTICES.md`, and
  `licenses/` under their standard documentation/license directories, remove
  the duplicate copies from `/usr/lib/infinit/`, and build the release tarball
  in a temporary staging directory without mutating the build bundle.
- The Android APK bundles `LICENSE`, `NATIVE_NOTICES.txt`, `STUDY_NOTICES.txt`,
  and `OFL-1.1.txt` under `assets/flutter_assets/assets/legal/`.
- Windows builds stage `LICENSE`, `NOTICE`, `THIRD_PARTY_NOTICES.md`, and
  `licenses/` into the portable bundle; `scripts/windows/installer.iss` sets
  `LicenseFile` to `licenses/Apache-2.0.txt`, and the release workflow rejects
  a bundle missing any legal file. `SHA256SUMS-windows` covers both the
  `Setup.exe` installer and `infinit-windows-portable.zip`.

### 6.5 Guards and Tests
- `scripts/audit/check_license.sh` runs the policy evaluator and checks that
  `THIRD_PARTY_NOTICES.md` names every bundled component (including `sqlite3`,
  `sqlite3_flutter_libs`, Vazirmatn, and Space Grotesk).
- `scripts/audit/check_packaging.sh` verifies bundle/package legal layout,
  shared-library boundaries, Android ABI libraries, and the APK `OFL-1.1.txt`
  asset.
- `scripts/audit/check_model_catalog.sh` / `verify_model_catalog.py` enforce the
  Tier 4 catalog rules; `python/tests/test_license_policy.py` covers the
  manifest schema, policy evaluator, PEP 503 normalization, source vs artifact
  SBOM scopes, ONNX checksum pins, and CLI pins.
- Verification commands:
  `bash scripts/audit/check_license.sh`,
  `bash scripts/audit/check_packaging.sh`,
  `bash scripts/audit/check_docs.sh`,
  and `(cd python && python3 -m pytest -q tests/test_license_policy.py tests/test_verify_model_catalog.py)`.

---

## 7. Verification Checklist (Definition of Done — `SKILL.md §11`)

Before merging any compliance or supply-chain change:
- `bash scripts/audit/check_license.sh` passes.
- `bash scripts/audit/check_model_catalog.sh` passes (including when testing
  a simulated new open-weight model entry).
- All 14 guards in `scripts/common/run_tests.sh` pass.
- `cd python && python3 -m pytest -q` passes with the policy unit tests.
- `cd app && flutter analyze --no-fatal-infos` and `flutter test` pass (if
  UI or `model_catalog.dart` changed).
- No status, roadmap, or handoff files were left tracked in Git, and
  `docs/infinit-skill/SKILL.md` reflects the updated contract.
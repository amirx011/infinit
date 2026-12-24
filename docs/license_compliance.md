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
| **Tier 1: Shipped / Linked Software & Assets** | `infinit` source, Flutter/Dart SDK & transitive packages in `app/pubspec.lock`, linked native libs (`stb_image`, `stb_image_write`, `onnxruntime`, `llama.cpp`/`ggml`, optional `OpenCV`), bundled fonts (`app/assets/fonts/**`) | **Strict Allowlist** (see §2) | Pinned versions + SHA-256 checksums, listed in `THIRD_PARTY_NOTICES.md`, `app/assets/legal/NATIVE_NOTICES.txt`, `licenses/`, and release SBOM |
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

This natively covers Flutter SDK, Dart SDK, `ffi`, `file_selector`, `crypto`,
`webview_flutter`, `flutter_math_fork`, `image`, `cupertino_icons`, transitive
packages in `app/pubspec.lock`, `onnxruntime`, `llama.cpp`/`ggml`, and
optional `OpenCV` without brittle per-package exemptions.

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
- **License Policy Gate:** In-repo Python script
  `scripts/audit/check_license_policy.py` (standard library only, zero extra
  dependencies), invoked from `scripts/audit/check_license.sh`. Evaluates
  Tier 1–4 rules against `docs/compliance/third_party_manifest.json`,
  `app/pubspec.lock`, `model_catalog.json`, and (in CI/release) Syft JSON.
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

## 6. Phased Implementation Plan

Execute in separate, logical commits (`AGENTS.md`). Fast checks (`ctest`,
`pytest`, `flutter analyze`, `flutter test`, `scripts/audit/*`) run at every
phase; **stop and request owner approval** before any external download/tool
installation (`SKILL.md §0.1`) or release build/packaging run (`SKILL.md §0`).

### Phase 1 — Policy, Manifest & Living Memory Sync (Offline, Docs/Data Only)
1. Commit this file at `docs/license_compliance.md`.
2. Create `docs/compliance/third_party_manifest.json` capturing:
   - Tier 1 code allowlist (`Apache-2.0`, `MIT`, `BSD-3-Clause`,
     `BSD-2-Clause`, `ISC`, `0BSD`, `Zlib`),
   - Tier 1 font allowlist (`OFL-1.1` under `app/assets/fonts/**`),
   - Dual-license selection (`stb_image` & `stb_image_write` -> `MIT`),
   - Native component pins (`llama.cpp` `v1.2.0` + SHA-256 from
     `assistant/CMakeLists.txt`, `onnxruntime` `1.32.0` placeholders until
     Phase 2 checksums are approved/verified).
3. Update `THIRD_PARTY_NOTICES.md` and `app/assets/legal/NATIVE_NOTICES.txt`
   to explicitly state `MIT (selected from MIT OR Unlicense)` for
   `stb_image`/`stb_image_write` and document the Tier 4 on-demand model
   catalog boundary.
4. Update `docs/infinit-skill/SKILL.md §3.11` to reference
   `docs/license_compliance.md` and the 4-tier model.
5. Verify: `bash scripts/audit/check_license.sh` and
   `bash scripts/audit/check_docs.sh`.
6. Suggested commit: `docs(compliance): adopt four-tier license policy and third-party manifest`

### Phase 2 — Supply-Chain Pinning & Checksum Hardening
> **Owner Approval Gate (`SKILL.md §0.1`):** Before fetching upstream checksums
> or resolving GitHub Action commit SHAs / pip hashes over the network, ask
> the owner for approval to query/download those metadata values.

1. **Pin GitHub Actions to 40-char commit SHAs** (keep version tag as inline
   comment for readability, e.g. `uses: actions/checkout@<40-char-sha> # v4`)
   in `.github/workflows/ci.yml` and `.github/workflows/release.yml`:
   - `actions/checkout@v4`
   - `actions/setup-python@v5`
   - `subosito/flutter-action@v2`
   - `actions/setup-java@v4`
   - `actions/upload-artifact@v4`
   - `actions/download-artifact@v4`
   - `softprops/action-gh-release@v2`
2. **Enforce SHA-256 verification for ONNX Runtime downloads:**
   - Add expected SHA-256 constants (matching
     `docs/compliance/third_party_manifest.json`) and `sha256sum -c` checks to
     `scripts/android/fetch_onnxruntime_android.sh` (AAR archive) and
     `scripts/common/fetch_onnxruntime.sh` (tarball). Fail immediately on
     mismatch before extracting.
3. **Verify local `third_party/llama.cpp` cache:**
   - Keep `URL_HASH SHA256` in `assistant/CMakeLists.txt` and add a check
     warning/failing if a local git checkout at `third_party/llama.cpp` drifts
     from the pinned `INFINIT_LLAMA_CPP_VERSION` tag/commit recorded in
     `docs/compliance/third_party_manifest.json`.
4. **Lock Python dev/test dependencies:**
   - Generate `python/requirements.lock` (exact `==` pins + hashes for Python
     3.12 CI) while keeping readable ranges in `python/requirements.txt` and
     `python/pyproject.toml`.
   - Point `.github/workflows/ci.yml` (`python` job) to install from
     `python/requirements.lock` with `--require-hashes`.
5. Verify: YAML syntax check, `bash scripts/audit/check_license.sh`, and
   `cd python && python3 -m pytest -q`.
6. Suggested commit: `build(supply-chain): pin CI actions, Python lockfile and ONNX checksums`

### Phase 3 — Dynamic Model Catalog Guard & Policy Script
1. Extend `scripts/audit/verify_model_catalog.py` to enforce Tier 4 rules:
   - Reject missing/blank/denylisted `license` values (`""`, `"UNKNOWN"`,
     `"TBD"`, `"All Rights Reserved"`).
   - Classify each model's license into `permissive` vs `notice_required`
     without failing on valid open-weight licenses (`Gemma`,
     `NVIDIA Nemotron Open Model License`, `OpenMDW-1.1`, `CC-BY-4.0`, etc.).
2. Add `scripts/audit/check_license_policy.py` (stdlib-only Python):
   - Validates `docs/compliance/third_party_manifest.json` schema.
   - Verifies that every workflow file under `.github/workflows/*.yml` uses
     40-char commit SHAs for `uses:` lines.
   - Verifies `app/pubspec.lock` packages against the Tier 1 allowlist (when
     license metadata or Syft JSON is provided) and confirms `OFL-1.1` is
     confined to `app/assets/fonts/**`.
   - Verifies dual-license selections (`stb_image`) have an explicit allowed
     branch recorded.
3. Wire `check_license_policy.py` into `scripts/audit/check_license.sh` so it
   runs automatically inside the existing 14 audit guards in
   `scripts/common/run_tests.sh`.
4. Add unit tests in `python/tests/` covering:
   - Tier 1 allowed vs forbidden licenses (e.g., `BSD-3-Clause` passes,
     `GPL-3.0-only` fails),
   - `OFL-1.1` allowed under `app/assets/fonts/` and rejected for code,
   - Dual-license `MIT OR Unlicense` passing when `MIT` is declared,
   - Tier 4 dynamic model addition (new custom open-weight license passes
     `verify_model_catalog.py`, while `"UNKNOWN"` or `""` fails).
5. Verify: `bash scripts/audit/check_license.sh`,
   `bash scripts/audit/check_model_catalog.sh`, and
   `cd python && python3 -m pytest -q`.
6. Suggested commit: `test(audit): add four-tier license policy evaluator and dynamic catalog rules`

### Phase 4 — Canonical `licenses/` Layout & Packaging Guards
> **Owner Approval Gate (`SKILL.md §0`):** Edit packaging scripts and guards
> first; only run `build_linux.sh` / `package_*.sh` / `build_android_apks.sh`
> to test full artifacts after the owner approves spending the build time.

1. Create a canonical `licenses/` directory at the repository root containing
   the full texts of all Tier 1 licenses used in shipped bundles:
   - `Apache-2.0.txt` (matching `LICENSE`)
   - `MIT.txt`
   - `BSD-3-Clause.txt`
   - `OFL-1.1.txt`
2. Update Linux packaging scripts so every artifact ships `LICENSE`,
   `NOTICE`, `THIRD_PARTY_NOTICES.md`, and `licenses/`:
   - `scripts/linux/package_linux.sh` (tar.gz bundle root)
   - `scripts/linux/package_deb.sh` (`/usr/share/doc/infinit/` + `licenses/`)
   - `scripts/linux/package_rpm.sh` (`%license` / `/usr/share/licenses/infinit/`)
   - `scripts/linux/package_appimage.sh` (`usr/share/licenses/infinit/`)
3. Confirm Android APK bundles `app/assets/legal/LICENSE`,
   `NATIVE_NOTICES.txt`, `STUDY_NOTICES.txt`, and Flutter's `LicenseRegistry`
   entries (including font OFL-1.1 notices).
4. Extend `scripts/audit/check_packaging.sh` to assert:
   - Presence of `LICENSE`, `NOTICE`, `THIRD_PARTY_NOTICES.md`, and
     `licenses/` inside staged bundles/packages when present,
   - No unexpected GPL shared libraries copied into the Linux bundle `lib/`
     directory (Tier 3 boundary check).
5. Suggested commit: `build(packaging): ship canonical licenses directory and verify bundle boundaries`

### Phase 5 — CI Compliance Gate & Release SBOM (`Syft`)
> **Owner Approval Gate (`SKILL.md §0.1`):** Ask the owner before adding any
> external tool download (`Syft`) to `.github/workflows/`.

1. Add a lightweight `compliance` job to `.github/workflows/ci.yml`:
   - Runs `bash scripts/audit/check_license.sh` and
     `bash scripts/audit/check_model_catalog.sh`.
   - Runs pinned `Syft` (`Apache-2.0`, verified by SHA-256) against the
     repository/lockfiles and feeds the SPDX JSON into
     `scripts/audit/check_license_policy.py --sbom <file>` to enforce Tier 1
     allowlist on every PR.
2. Extend `.github/workflows/release.yml`:
   - Generate both `SPDX` (`infinit-<version>.spdx.json`) and `CycloneDX`
     (`infinit-<version>.cdx.json`) SBOMs from the staged release artifacts.
   - Attach the SBOM files and `THIRD_PARTY_NOTICES.md` as GitHub Release
     assets alongside the existing binaries and checksums.
3. Update `docs/infinit-skill/SKILL.md §3.11` and `§11` with the finalized
   compliance commands and verified measurements (`SKILL.md §0.2`).
4. Suggested commit: `ci(compliance): add SBOM generation and tiered license policy gate`

---

## 7. Verification Checklist (Definition of Done — `SKILL.md §11`)

Before closing any implementation phase:
- `bash scripts/audit/check_license.sh` passes.
- `bash scripts/audit/check_model_catalog.sh` passes (including when testing
  a simulated new open-weight model entry).
- All 14 guards in `scripts/common/run_tests.sh` pass.
- `cd python && python3 -m pytest -q` passes with the new policy unit tests.
- `cd app && flutter analyze --no-fatal-infos` and `flutter test` pass (if
  UI or `model_catalog.dart` changed).
- No status, roadmap, or handoff files were left tracked in Git, and
  `docs/infinit-skill/SKILL.md` reflects the updated contract.
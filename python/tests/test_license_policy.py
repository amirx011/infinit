import copy
import importlib.util
import json
import pathlib

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "audit" / "check_license_policy.py"


def _load_module():
    spec = importlib.util.spec_from_file_location("check_license_policy", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


policy = _load_module()


@pytest.fixture()
def manifest():
    return json.loads(
        (ROOT / "docs" / "compliance" / "third_party_manifest.json").read_text(
            encoding="utf-8"
        )
    )


def test_shipped_manifest_workflows_and_lock_pass(manifest):
    assert policy.validate_manifest_schema(manifest) == []
    assert policy.validate_model_catalog(manifest) == []
    assert policy.validate_workflows(manifest) == []
    assert policy.validate_pubspec_lock(manifest) == []


def test_syft_pin_matches_the_generator_script(manifest):
    cli = manifest["tier2_tooling_inventory"]["approved_compliance_cli"][0]
    assert cli["name"] == "syft"
    assert cli["version"] == "1.58.0"
    assert policy._is_sha256(cli["sha256"])
    assert policy.validate_manifest_schema(manifest) == []
    drifted = copy.deepcopy(manifest)
    drifted["tier2_tooling_inventory"]["approved_compliance_cli"][0]["version"] = "1.58.1"
    problems = "\n".join(policy.validate_manifest_schema(drifted))
    assert "not pinned" in problems


def test_appimagetool_pin_matches_the_generator_script(manifest):
    tools = manifest["tier2_tooling_inventory"]["approved_compliance_cli"]
    cli = next(entry for entry in tools if entry["name"] == "appimagetool")
    assert cli["version"] == "1.9.1"
    assert policy._is_sha256(cli["sha256"])
    assert policy.validate_manifest_schema(manifest) == []
    drifted_version = copy.deepcopy(manifest)
    for entry in drifted_version["tier2_tooling_inventory"]["approved_compliance_cli"]:
        if entry["name"] == "appimagetool":
            entry["version"] = "1.9.2"
    problems = "\n".join(policy.validate_manifest_schema(drifted_version))
    assert "not pinned in scripts/linux/package_appimage.sh" in problems
    drifted_hash = copy.deepcopy(manifest)
    for entry in drifted_hash["tier2_tooling_inventory"]["approved_compliance_cli"]:
        if entry["name"] == "appimagetool":
            entry["sha256"] = "0" * 64
    problems = "\n".join(policy.validate_manifest_schema(drifted_hash))
    assert "not pinned in scripts/linux/package_appimage.sh" in problems


def test_onnx_checksum_pins_match_fetch_scripts(manifest):
    onnx = next(
        entry
        for entry in manifest["tier1_components"]["native"]
        if entry["name"] == "ONNX Runtime"
    )
    assert policy._is_sha256(onnx["checksums"]["win-x64-zip"])
    assert policy.validate_manifest_schema(manifest) == []
    missing = copy.deepcopy(manifest)
    for entry in missing["tier1_components"]["native"]:
        if entry["name"] == "ONNX Runtime":
            del entry["checksums"]["win-x64-zip"]
    problems = "\n".join(policy.validate_manifest_schema(missing))
    assert "manifest: ONNX Runtime checksum win-x64-zip is not pinned" in problems
    drifted = copy.deepcopy(manifest)
    for entry in drifted["tier1_components"]["native"]:
        if entry["name"] == "ONNX Runtime":
            entry["checksums"]["win-x64-zip"] = "0" * 64
    problems = "\n".join(policy.validate_manifest_schema(drifted))
    assert "not pinned in scripts/windows/build_windows.ps1" in problems


def test_model_catalog_denylist_and_bundled_weight_checks(tmp_path, manifest):
    catalog_dir = tmp_path / "app" / "assets" / "assistant"
    catalog_dir.mkdir(parents=True)
    catalog = catalog_dir / "model_catalog.json"
    catalog.write_text(
        json.dumps(
            {
                "schema_version": 1,
                "models": [
                    {"id": "custom", "license": "OpenMDW-1.1"},
                    {"id": "bad", "license": "UNKNOWN"},
                    {"id": "blank", "license": "  "},
                ],
            }
        ),
        encoding="utf-8",
    )
    problems = "\n".join(policy.validate_model_catalog(manifest, root=tmp_path))
    assert "bad" in problems and "denylisted" in problems
    assert "blank" in problems
    assert "custom" not in problems
    (tmp_path / "app" / "assets" / "assistant" / "leaked.gguf").write_bytes(b"weight")
    problems = "\n".join(policy.validate_model_catalog(manifest, root=tmp_path))
    assert "leaked.gguf" in problems and "metadata only" in problems


def test_tier1_allowlist_accepts_permissive_and_rejects_copyleft(manifest):
    assert policy.expression_allowed("BSD-3-Clause", manifest)
    assert policy.expression_allowed("MIT", manifest)
    assert policy.expression_allowed("Apache-2.0", manifest)
    assert policy.expression_allowed("ISC", manifest)
    assert policy.expression_problem("GPL-3.0-only", manifest)
    assert policy.expression_problem("AGPL-3.0-or-later", manifest)
    assert policy.expression_problem("LGPL-2.1-only", manifest)
    assert policy.expression_problem("NOASSERTION", manifest)
    assert policy.expression_problem("UNKNOWN", manifest)


def test_ofl_is_confined_to_font_paths(manifest):
    font = "app/assets/fonts/Vazirmatn-Regular.ttf"
    assert policy.expression_allowed("OFL-1.1", manifest, path=font)
    assert not policy.expression_allowed("OFL-1.1", manifest)
    assert not policy.expression_allowed(
        "OFL-1.1", manifest, path="app/lib/src/features/assistant/model.dart"
    )
    assert not policy.expression_allowed(
        "OFL-1.1", manifest, path="app/assets/fonts/../fonts-other/X.ttf"
    )
    assert policy.expression_problem("OFL-1.1", manifest, path=font) is None
    assert policy.expression_problem("OFL-1.1", manifest, path="app/assets/icons/a.ttf")


def test_dual_license_passes_when_allowed_branch_is_selected(manifest):
    assert policy.expression_allowed("MIT OR Unlicense", manifest)
    assert policy.expression_problem("MIT OR Unlicense", manifest) is None
    broken = copy.deepcopy(manifest)
    broken["dual_license_selections"][0]["selected_spdx"] = "GPL-3.0-only"
    problems = "\n".join(policy.validate_manifest_schema(broken))
    assert "selected branch" in problems or "not in the Tier 1 allowlist" in problems


def test_dual_license_selection_must_be_recorded(manifest):
    broken = copy.deepcopy(manifest)
    broken["dual_license_selections"][0]["upstream_spdx"] = "MIT OR Apache-2.0"
    broken["dual_license_selections"][0]["selected_spdx"] = "GPL-3.0-only"
    problems = "\n".join(policy.validate_manifest_schema(broken))
    assert "not in 'MIT OR Apache-2.0'" in problems or "not in the Tier 1" in problems


def test_manifest_rejects_ofl_in_code_and_unpinned_actions(manifest):
    broken = copy.deepcopy(manifest)
    broken["tiers"]["tier1_shipped"]["code_allowlist_spdx"].append("OFL-1.1")
    broken["tier2_tooling_inventory"]["github_actions"]["actions"][0][
        "pinned_sha"
    ] = "v4"
    problems = "\n".join(policy.validate_manifest_schema(broken))
    assert "OFL-1.1 must not be in the code allowlist" in problems
    assert "pinned_sha" in problems


def test_pubspec_lock_license_metadata_is_evaluated(manifest):
    dart = manifest["tier1_components"]["dart_packages"]
    license_map = {entry["name"]: entry["spdx"] for entry in dart["packages"]}
    assert policy.validate_pubspec_lock(manifest, license_map=license_map) == []
    license_map["crypto"] = "GPL-3.0-only"
    problems = "\n".join(policy.validate_pubspec_lock(manifest, license_map=license_map))
    assert "crypto" in problems and "not in the Tier 1 allowlist" in problems
    del license_map["crypto"]
    problems = "\n".join(policy.validate_pubspec_lock(manifest, license_map=license_map))
    assert "license metadata missing for pubspec.lock package crypto" in problems


def _write_sbom(tmp_path, packages):
    path = tmp_path / "sbom.spdx.json"
    path.write_text(
        json.dumps({"spdxVersion": "SPDX-2.3", "packages": packages}),
        encoding="utf-8",
    )
    return path


def test_sbom_accepts_allowlisted_and_manifest_resolved_packages(tmp_path, manifest):
    sbom = _write_sbom(
        tmp_path,
        [
            {
                "name": "fixture-package",
                "versionInfo": "1.0.0",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "MIT",
                "sourceInfo": "acquired package info from pubspec manifest: /app/pubspec.lock",
            },
            {
                "name": "archive",
                "versionInfo": "3.6.1",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "sourceInfo": "acquired package info from pubspec manifest: /app/pubspec.lock",
            },
            {
                "name": "infinit",
                "versionInfo": "1.1.8+121",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "sourceInfo": "acquired package info from pubspec manifest: /app/pubspec.yaml",
            },
            {
                "name": "actions/checkout",
                "versionInfo": "v4",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "sourceInfo": "acquired package info from GitHub Actions workflow file: /.github/workflows/ci.yml",
            },
        ],
    )
    assert policy.validate_sbom(manifest, sbom) == []


def test_sbom_rejects_forbidden_unknown_and_misplaced_ofl(tmp_path, manifest):
    sbom = _write_sbom(
        tmp_path,
        [
            {
                "name": "copyleft-lib",
                "versionInfo": "1.0",
                "licenseConcluded": "GPL-3.0-only",
                "sourceInfo": "/lib/libcopyleft.so",
            },
            {
                "name": "mystery-lib",
                "versionInfo": "1.0",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "sourceInfo": "/lib/libmystery.so",
            },
            {
                "name": "misplaced-font",
                "versionInfo": "1.0",
                "licenseConcluded": "OFL-1.1",
                "sourceInfo": "/app/lib/misplaced_font.dart",
            },
            {
                "name": "Vazirmatn",
                "versionInfo": "1.0",
                "licenseConcluded": "OFL-1.1",
                "sourceInfo": "/app/assets/fonts/Vazirmatn-Regular.ttf",
            },
        ],
    )
    problems = "\n".join(policy.validate_sbom(manifest, sbom))
    assert "copyleft-lib" in problems
    assert "mystery-lib" in problems
    assert "misplaced-font" in problems
    assert "Vazirmatn" not in problems


def test_sbom_normalizes_pep503_python_lock_names(tmp_path, manifest):
    sbom = _write_sbom(
        tmp_path,
        [
            {
                "name": "typing_extensions",
                "versionInfo": "4.16.0",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "sourceInfo": "acquired package info from python requirements: /python/requirements.lock",
            },
            {
                "name": "python_dateutil",
                "versionInfo": "4.0.0",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "sourceInfo": "acquired package info from python requirements: /python/requirements.lock",
            },
        ],
    )
    assert policy.validate_sbom(manifest, sbom) == []


def test_sbom_artifacts_scope_allows_unasserted_binaries_but_blocks_copyleft(tmp_path, manifest):
    sbom = _write_sbom(
        tmp_path,
        [
            {
                "name": "androidx.core:core",
                "versionInfo": "1.13.1",
                "licenseConcluded": "NOASSERTION",
                "licenseDeclared": "NOASSERTION",
                "sourceInfo": "acquired package info from apk: /dist/infinit-android.apk",
            },
            {
                "name": "kotlin-stdlib",
                "versionInfo": "2.0.0",
                "licenseConcluded": "Apache-2.0",
                "sourceInfo": "acquired package info from apk: /dist/infinit-android.apk",
            },
        ],
    )
    assert policy.validate_sbom(manifest, sbom, scope="artifacts") == []
    assert any("NOASSERTION" in msg for msg in policy.validate_sbom(manifest, sbom, scope="source"))

    tainted = _write_sbom(
        tmp_path,
        [
            {
                "name": "libavcodec",
                "versionInfo": "6.0",
                "licenseConcluded": "GPL-3.0-or-later",
                "sourceInfo": "acquired package info from deb: /dist/infinit.deb",
            },
            {
                "name": "misplaced-font",
                "versionInfo": "1.0",
                "licenseConcluded": "OFL-1.1",
                "sourceInfo": "/dist/app/lib/misplaced_font.dart",
            },
        ],
    )
    problems = "\n".join(policy.validate_sbom(manifest, tainted, scope="artifacts"))
    assert "libavcodec" in problems
    assert "misplaced-font" in problems

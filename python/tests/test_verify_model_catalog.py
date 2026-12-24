import importlib.util
import json
import pathlib

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "audit" / "verify_model_catalog.py"


def _load_module():
    spec = importlib.util.spec_from_file_location("verify_model_catalog", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


verify = _load_module()


def _model(**overrides):
    base = {
        "id": "fixture-q4km",
        "name": "Fixture",
        "tier": "test",
        "repo": "owner/repo",
        "filename": "Fixture-Q4_K_M.gguf",
        "revision": "a" * 40,
        "download_url": "https://huggingface.co/owner/repo/resolve/"
        + "a" * 40
        + "/Fixture-Q4_K_M.gguf",
        "sha256": "b" * 64,
        "size_bytes": 1048576,
        "approx_size_mb": 1,
        "min_ram_mb": 1024,
        "recommended_ctx": 4096,
        "quality_rank": 1,
        "supports_tool_calling": True,
        "thinking_mode": "none",
        "languages": ["en"],
        "license": "MIT",
    }
    base.update(overrides)
    return base


def _document(models=None):
    return {
        "schema_version": 1,
        "default_hf_host": "huggingface.co",
        "models": [_model()] if models is None else models,
    }


def test_shipped_catalog_and_mirror_verify():
    _, models = verify.load_catalog(verify.DEFAULT_CATALOG)
    mirror = verify.parse_dart_mirror(verify.DEFAULT_DART)
    verify.compare_mirror(models, mirror)
    assert len(models) >= 9
    assert all(len(model["revision"]) == 40 for model in models)
    assert all(len(model["sha256"]) == 64 for model in models)


def test_valid_document_normalizes_fields():
    models = verify.validate_catalog_document(_document())
    assert models == [
        {
            "id": "fixture-q4km",
            "name": "Fixture",
            "url": "https://huggingface.co/owner/repo/resolve/"
            + "a" * 40
            + "/Fixture-Q4_K_M.gguf",
            "sha256": "b" * 64,
            "sizeBytes": 1048576,
            "minRamMb": 1024,
            "contextLength": 4096,
            "qualityRank": 1,
            "quantization": "Q4_K_M",
            "tier": "test",
            "repo": "owner/repo",
            "filename": "Fixture-Q4_K_M.gguf",
            "revision": "a" * 40,
            "supportsToolCalling": True,
            "thinkingMode": "none",
            "languages": ["en"],
            "license": "MIT",
        }
    ]


@pytest.mark.parametrize(
    "overrides, needle",
    [
        ({"revision": "main"}, "pinned 40-character"),
        ({"sha256": "not-a-hash"}, "64 lowercase hex"),
        ({"download_url": "https://example.invalid/file.gguf"}, "download_url"),
        ({"repo": "not-a-repo"}, "owner/name"),
        ({"filename": "model.bin"}, ".gguf"),
        ({"filename": "mmproj-model.gguf"}, "vision projector"),
        ({"size_bytes": 1048576, "approx_size_mb": 2}, "approx_size_mb"),
        ({"size_bytes": 0}, "positive integer"),
        ({"supports_tool_calling": "yes"}, "boolean"),
        ({"thinking_mode": "sometimes"}, "thinking_mode"),
        ({"thinking_mode": True}, "thinking_mode"),
        ({"languages": []}, "languages"),
        ({"quality_rank": 0}, "positive integer"),
    ],
)
def test_rejects_unpinned_or_malformed_entries(overrides, needle):
    with pytest.raises(verify.CatalogError, match=needle):
        verify.validate_catalog_document(_document([_model(**overrides)]))


@pytest.mark.parametrize(
    "license_value",
    ["", "   ", "UNKNOWN", "unknown", "TBD", "All Rights Reserved"],
)
def test_rejects_missing_or_denylisted_model_license(license_value):
    with pytest.raises(verify.CatalogError, match="licen[cs]e"):
        verify.validate_catalog_document(_document([_model(license=license_value)]))


@pytest.mark.parametrize(
    "license_value",
    [
        "Apache-2.0",
        "MIT",
        "BSD-3-Clause",
        "Gemma",
        "NVIDIA Nemotron Open Model License",
        "OpenMDW-1.1",
        "CC-BY-4.0",
        "Acme Community Model Terms 2026",
    ],
)
def test_accepts_dynamic_open_weight_licenses(license_value):
    models = verify.validate_catalog_document(_document([_model(license=license_value)]))
    assert models[0]["license"] == license_value
    assert verify.classify_license(license_value) in {"permissive", "notice_required"}


@pytest.mark.parametrize(
    "license_value, expected",
    [
        ("Apache-2.0", "permissive"),
        ("MIT", "permissive"),
        ("BSD-3-Clause", "permissive"),
        ("Gemma", "notice_required"),
        ("NVIDIA Nemotron Open Model License", "notice_required"),
        ("OpenMDW-1.1", "notice_required"),
        ("CC-BY-4.0", "notice_required"),
        ("Future Custom Model Licence", "notice_required"),
    ],
)
def test_classifies_licenses_without_model_exceptions(license_value, expected):
    assert verify.classify_license(license_value) == expected


def test_rejects_duplicate_ids_and_bad_root():
    with pytest.raises(verify.CatalogError, match="duplicate id"):
        verify.validate_catalog_document(_document([_model(), _model()]))
    with pytest.raises(verify.CatalogError, match="schema_version"):
        verify.validate_catalog_document({"schema_version": 2, "models": []})
    with pytest.raises(verify.CatalogError, match="default_hf_host"):
        verify.validate_catalog_document(
            {"schema_version": 1, "default_hf_host": "https://hf.co", "models": []}
        )


def test_mirror_mismatch_is_reported():
    _, models = verify.load_catalog(verify.DEFAULT_CATALOG)
    mirror = verify.parse_dart_mirror(verify.DEFAULT_DART)
    mirror[0] = dict(mirror[0], sha256="0" * 64)
    with pytest.raises(verify.CatalogError, match="sha256"):
        verify.compare_mirror(models, mirror)


def test_dart_mirror_parser_handles_parentheses_in_names(tmp_path):
    path = tmp_path / "mirror.dart"
    path.write_text(
        "const List<ModelSpec> kModelCatalog = <ModelSpec>[\n"
        "  ModelSpec(\n"
        "    id: 'a',\n"
        "    name: 'Model (Test)',\n"
        "    url: 'https://example.invalid/a.gguf',\n"
        "    sha256: 'c',\n"
        "    sizeBytes: 10,\n"
        "    minRamMb: 20,\n"
        "    contextLength: 30,\n"
        "    qualityRank: 1,\n"
        "    quantization: 'Q4_K_M',\n"
        "    tier: 't',\n"
        "    repo: 'o/r',\n"
        "    filename: 'a.gguf',\n"
        "    revision: 'd',\n"
        "    supportsToolCalling: true,\n"
        "    thinkingMode: 'none',\n"
        "    languages: ['en', 'fa'],\n"
        "    license: 'MIT',\n"
        "  ),\n"
        "];\n",
        encoding="utf-8",
    )
    models = verify.parse_dart_mirror(path)
    assert models[0]["name"] == "Model (Test)"
    assert models[0]["languages"] == ["en", "fa"]


def test_online_verification_checks_commit_size_and_oid(monkeypatch):
    models = verify.validate_catalog_document(_document())

    def fake_fetch(url, _timeout):
        if url.endswith("/api/models/owner/repo/revision/" + "a" * 40):
            return {"sha": "a" * 40}
        assert url.endswith("/tree/" + "a" * 40)
        return [
            {
                "path": "Fixture-Q4_K_M.gguf",
                "size": 1048576,
                "lfs": {"oid": "sha256:" + "b" * 64},
            }
        ]

    monkeypatch.setattr(verify, "_fetch_json", fake_fetch)
    assert verify.verify_online(models) == []


def test_online_verification_reports_mismatch(monkeypatch):
    models = verify.validate_catalog_document(_document())

    def fake_fetch(url, _timeout):
        if "/revision/" in url:
            return {"sha": "c" * 40}
        return [
            {
                "path": "Fixture-Q4_K_M.gguf",
                "size": 1,
                "lfs": {"oid": "sha256:" + "d" * 64},
            }
        ]

    monkeypatch.setattr(verify, "_fetch_json", fake_fetch)
    problems = "\n".join(verify.verify_online(models))
    assert "resolved to" in problems
    assert "size" in problems
    assert "LFS SHA-256" in problems


def test_cli_reports_bad_catalog(tmp_path, capsys):
    bad = tmp_path / "catalog.json"
    bad.write_text(json.dumps({"schema_version": 1, "models": []}), encoding="utf-8")
    assert verify.main(["--catalog", str(bad)]) == 1
    assert "verify_model_catalog:" in capsys.readouterr().err

"""The MathRecog golden manifest and its scorer are part of the test suite.

``make harness`` runs the scorer as a standalone gate; this test runs the same
scorer inside pytest so a regression in the pinned readings or the manifest
fails ``run_tests.sh`` and CI without needing the ONNX runtime.
"""

from __future__ import annotations

import importlib.util
import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
HARNESS = ROOT / "scripts" / "harness_mathrecog_eval.py"
MANIFEST = ROOT / "testdata" / "mathrecog_eval.jsonl"
CORPUS_MANIFEST = ROOT / "scanner" / "corpus" / "rendered" / "manifest.jsonl"


def _load_harness():
    spec = importlib.util.spec_from_file_location("infinit_mathrecog_harness", HARNESS)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def test_mathrecog_golden_manifest_covers_the_rendered_corpus():
    rows = _load_harness()._load_rows(MANIFEST)
    assert len(rows) == 100, f"expected 50 cases x 2 variants, got {len(rows)}"

    cases = [
        json.loads(line)
        for line in CORPUS_MANIFEST.read_text(encoding="utf-8").splitlines()
        if line.strip()
    ]
    expected_keys = {
        (case["id"], variant) for case in cases for variant in ("clean", "photo")
    }
    actual_keys = {(row["id"], row["variant"]) for row in rows}
    assert actual_keys == expected_keys

    by_key = {(row["id"], row["variant"]): row for row in rows}
    for case in cases:
        for variant in ("clean", "photo"):
            row = by_key[(case["id"], variant)]
            assert row["expected_latex"] == case["expect_text"]
            assert row["source_latex"] == case["latex"]


def test_mathrecog_golden_thresholds_hold():
    harness = _load_harness()
    metrics = harness.evaluate(harness._load_rows(MANIFEST))
    assert metrics["exact_match_rate"] >= 0.98, metrics
    assert metrics["avg_cer"] <= 0.02, metrics


def test_normalize_latex_ignores_layout_only_differences():
    harness = _load_harness()
    assert harness.normalize_latex("$\\left( x + 1 \\right)$") == "(x+1)"
    assert harness.normalize_latex("x / 2") == "x/2"
    assert harness.normalize_latex("x/2") != harness.normalize_latex("X/2")

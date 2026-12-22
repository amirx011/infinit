#!/usr/bin/env python3
"""Golden regression gate for the formula recognizer's readings.

``testdata/mathrecog_eval.jsonl`` pins the readings of the committed scanner
corpus (``scanner/corpus/rendered/``), one row per case and variant:

    {"id": "case_00", "variant": "clean", "source_latex": "$3+4$",
     "expected_latex": "3+4", "predicted_latex": "3+4"}

The live evaluator is ``scanner/tools/run_corpus.py`` (it needs the ONNX
runtime and the staged model).  Its ``--json-out`` file can be turned into a
fresh manifest when the model or preprocessing changes; this gate then makes
that accuracy change explicit and rejects a regression below the thresholds.

``expected_latex`` / ``predicted_latex`` hold the expression text the
recognizer emits (project syntax, not TeX); the rendered source is kept in
``source_latex`` for context.

Exit codes follow the harness contract: 0 pass, 1 regression, 2 setup error.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
DEFAULT_MANIFEST = ROOT / "testdata" / "mathrecog_eval.jsonl"
DEFAULT_REPORT = ROOT / "reports" / "harness_mathrecog_report.json"

_SPACING = re.compile(r"\\(?:quad|qquad|,|;|!|:|\s)")
_WRAPPERS = re.compile(r"\\(?:left|right|displaystyle|textstyle)\b")


def normalize_latex(expr: str) -> str:
    """Canonical form for comparison: no delimiters, spaces or layout macros."""
    text = str(expr).strip()
    text = text.removeprefix("$$").removesuffix("$$")
    text = text.removeprefix("$").removesuffix("$")
    text = _WRAPPERS.sub("", text)
    text = _SPACING.sub("", text)
    text = re.sub(r"\s+", "", text)
    return text


def levenshtein(a: str, b: str) -> int:
    if len(a) < len(b):
        a, b = b, a
    if not b:
        return len(a)
    previous = list(range(len(b) + 1))
    for i, ca in enumerate(a, 1):
        current = [i]
        for j, cb in enumerate(b, 1):
            cost = 0 if ca == cb else 1
            current.append(
                min(
                    current[j - 1] + 1,
                    previous[j] + 1,
                    previous[j - 1] + cost,
                )
            )
        previous = current
    return previous[-1]


def _load_rows(path: pathlib.Path) -> list[dict]:
    rows: list[dict] = []
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip():
            continue
        try:
            row = json.loads(line)
        except json.JSONDecodeError as error:
            raise ValueError(f"{path}:{number}: invalid JSON: {error}") from error
        if not isinstance(row, dict):
            raise ValueError(f"{path}:{number}: expected a JSON object")
        for field in ("expected_latex", "predicted_latex"):
            if field not in row:
                raise ValueError(f"{path}:{number}: missing {field}")
        rows.append(row)
    return rows


def evaluate(rows: list[dict]) -> dict:
    total = len(rows)
    exact = 0
    total_cer = 0.0
    failures: list[dict] = []
    variants: dict[str, dict] = {}

    for row in rows:
        expected = normalize_latex(row["expected_latex"])
        predicted = normalize_latex(row["predicted_latex"])
        distance = levenshtein(expected, predicted)
        cer = distance / max(1, len(expected))
        total_cer += cer
        is_exact = expected == predicted
        if is_exact:
            exact += 1
        else:
            failures.append(
                {
                    "id": row.get("id"),
                    "variant": row.get("variant"),
                    "expected": expected,
                    "predicted": predicted,
                    "cer": round(cer, 4),
                }
            )
        variant = str(row.get("variant") or "all")
        bucket = variants.setdefault(
            variant, {"samples": 0, "exact": 0, "total_cer": 0.0}
        )
        bucket["samples"] += 1
        bucket["exact"] += 1 if is_exact else 0
        bucket["total_cer"] += cer

    variant_summary = {
        name: {
            "samples": bucket["samples"],
            "exact_match_rate": round(bucket["exact"] / bucket["samples"], 4),
            "avg_cer": round(bucket["total_cer"] / bucket["samples"], 4),
        }
        for name, bucket in sorted(variants.items())
    }

    return {
        "samples": total,
        "exact_match_rate": round(exact / total, 4),
        "avg_cer": round(total_cer / total, 4),
        "variants": variant_summary,
        "failures": failures[:25],
        "failures_count": len(failures),
    }


def _write_report(report: dict, out: str) -> None:
    payload = json.dumps(report, indent=2, ensure_ascii=False) + "\n"
    if out == "-":
        sys.stdout.write(payload)
        return
    path = pathlib.Path(out)
    if not path.is_absolute():
        path = ROOT / path
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(payload, encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--manifest",
        default=str(DEFAULT_MANIFEST),
        help="JSONL rows with id, expected_latex and predicted_latex",
    )
    parser.add_argument("--min-exact-match", type=float, default=0.98)
    parser.add_argument("--max-avg-cer", type=float, default=0.02)
    parser.add_argument(
        "--json-out",
        default=str(DEFAULT_REPORT.relative_to(ROOT)),
        help="report path relative to the repository root, or - for stdout",
    )
    parser.add_argument("--quiet", action="store_true", help="suppress stdout summary")
    args = parser.parse_args()

    manifest = pathlib.Path(args.manifest)
    if not manifest.is_absolute():
        manifest = ROOT / manifest
    if not manifest.is_file():
        print(f"[MathRecog Harness] SETUP ERROR: manifest not found: {manifest}", file=sys.stderr)
        return 2
    try:
        rows = _load_rows(manifest)
    except (OSError, ValueError) as error:
        print(f"[MathRecog Harness] SETUP ERROR: {error}", file=sys.stderr)
        return 2
    if not rows:
        print("[MathRecog Harness] SETUP ERROR: empty manifest", file=sys.stderr)
        return 2
    if not 0.0 <= args.min_exact_match <= 1.0 or args.max_avg_cer < 0.0:
        print("[MathRecog Harness] SETUP ERROR: invalid threshold", file=sys.stderr)
        return 2

    metrics = evaluate(rows)
    passed = (
        metrics["exact_match_rate"] >= args.min_exact_match
        and metrics["avg_cer"] <= args.max_avg_cer
    )
    report = {
        "harness": "mathrecog_golden_eval",
        "manifest": manifest.relative_to(ROOT).as_posix()
        if manifest.is_relative_to(ROOT)
        else str(manifest),
        **metrics,
        "thresholds": {
            "min_exact_match": args.min_exact_match,
            "max_avg_cer": args.max_avg_cer,
        },
        "status": "PASS" if passed else "FAIL",
    }

    try:
        _write_report(report, args.json_out)
    except OSError as error:
        print(f"[MathRecog Harness] SETUP ERROR: cannot write report: {error}", file=sys.stderr)
        return 2

    if not args.quiet:
        print(
            "[MathRecog Harness] Status={status} | Exact={exact:.2%} "
            "| AvgCER={cer:.4f} | Samples={samples}".format(
                status=report["status"],
                exact=report["exact_match_rate"],
                cer=report["avg_cer"],
                samples=report["samples"],
            )
        )
        for failure in report["failures"][:10]:
            print(
                "  - {id} [{variant}] expected {expected!r}, got {predicted!r} "
                "(CER {cer})".format(**failure)
            )
    return 0 if passed else 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Generate the JSON translation health report.

Usage:
    python3 scripts/i18n/report.py
    python3 scripts/i18n/report.py --out reports/i18n.json --check

The report covers every manifest locale, while the zero-debt `--check` gate
only judges `shipping` locales (drafts are allowed to be incomplete).  The
default output is the git-ignored `reports/i18n.json`.
"""

from __future__ import annotations

import argparse
import json
import pathlib

from common import (
    ROOT,
    category_of,
    collect_test_keys,
    collect_usage,
    draft_codes,
    english_prose,
    formula_tokens,
    load_catalogue,
    load_manifest,
    manifest_entries,
    message_problems,
    placeholders,
    shipping_codes,
)

REPORT_REL = "reports/i18n.json"


def _locale_report(
    code: str,
    status: str,
    english: dict[str, str],
    catalogue: dict[str, str],
) -> dict:
    english_keys = set(english)
    target_keys = set(catalogue)
    missing = sorted(english_keys - target_keys)
    empty = sorted(
        key for key, value in catalogue.items() if not str(value).strip()
    )
    extra = sorted(target_keys - english_keys)

    placeholder_mismatches: list[dict] = []
    template_mismatches: list[dict] = []
    formula_mismatches: list[dict] = []
    for key in sorted(english_keys & target_keys):
        value = catalogue[key]
        if not str(value).strip():
            continue
        expected_placeholders = sorted(placeholders(english[key]))
        actual_placeholders = sorted(placeholders(value))
        if expected_placeholders != actual_placeholders:
            placeholder_mismatches.append(
                {
                    "key": key,
                    "expected": expected_placeholders,
                    "actual": actual_placeholders,
                }
            )
        template_issues = message_problems(english[key], value, code)
        if template_issues:
            template_mismatches.append(
                {"key": key, "problems": template_issues}
            )
        expected_formulas = formula_tokens(english[key])
        actual_formulas = formula_tokens(value)
        if expected_formulas != actual_formulas:
            formula_mismatches.append(
                {
                    "key": key,
                    "expected": dict(expected_formulas),
                    "actual": dict(actual_formulas),
                }
            )

    untranslated = sorted(
        key
        for key, value in catalogue.items()
        if code != "en"
        and key in english
        and key != "__meta.rtl"
        and value == english[key]
        and english_prose(value)
    )
    needs = sorted(set(missing) | set(empty) | set(untranslated))

    categories: dict[str, dict[str, int]] = {}
    for key in needs:
        bucket = categories.setdefault(
            category_of(key), {"missing": 0, "empty": 0, "english": 0}
        )
        if key in missing or key in empty:
            if key in missing:
                bucket["missing"] += 1
            else:
                bucket["empty"] += 1
        if key in untranslated:
            bucket["english"] += 1

    covered = sum(
        1
        for key in english_keys
        if key in catalogue and str(catalogue[key]).strip()
    )
    total = len(english_keys)

    return {
        "code": code,
        "status": status,
        "keys": len(catalogue),
        "coverage_percent": round(100.0 * covered / total, 1) if total else 100.0,
        "missing_count": len(missing),
        "missing": missing,
        "empty_count": len(empty),
        "empty": empty,
        "extra_count": len(extra),
        "extra": extra,
        "placeholder_mismatch_count": len(placeholder_mismatches),
        "placeholder_mismatches": placeholder_mismatches,
        "template_mismatch_count": len(template_mismatches),
        "template_mismatches": template_mismatches,
        "formula_mismatch_count": len(formula_mismatches),
        "formula_mismatches": formula_mismatches,
        "untranslated_english_count": len(untranslated),
        "untranslated_english": untranslated,
        "needs_translation_count": len(needs),
        "needs_translation": needs,
        "categories": dict(sorted(categories.items())),
    }


def build_report(root: pathlib.Path = ROOT) -> dict:
    manifest = load_manifest(root)
    english = load_catalogue(root, "en")
    if english is None:
        raise SystemExit(f"missing source catalogue: {root / 'app/assets/i18n/en.json'}")
    entries = manifest_entries(root)
    shipping = shipping_codes(root)
    drafts = draft_codes(root)

    locales: dict[str, dict] = {}
    for entry in entries:
        catalogue = load_catalogue(root, entry.code) or {}
        locales[entry.code] = _locale_report(
            entry.code,
            entry.status,
            english,
            catalogue,
        )

    used, usage = collect_usage(root, english.keys())
    test_keys = collect_test_keys(root, english.keys())
    unused = sorted(
        key
        for key in set(english) - used - test_keys
        if not key.startswith("error.")
    )
    top_used = [
        {"key": key, "count": count}
        for key, count in sorted(usage.items(), key=lambda item: (-item[1], item[0]))[:50]
    ]

    shipping_problems: list[str] = []
    for code in shipping:
        row = locales[code]
        for field, label in (
            ("missing_count", "missing keys"),
            ("empty_count", "empty values"),
            ("extra_count", "extra keys"),
            ("placeholder_mismatch_count", "placeholder mismatches"),
            ("template_mismatch_count", "message template problems"),
            ("formula_mismatch_count", "formula mismatches"),
            ("untranslated_english_count", "English sentences"),
        ):
            if row[field]:
                shipping_problems.append(f"{code}: {row[field]} {label}")

    totals = {
        "missing": sum(locales[code]["missing_count"] for code in shipping if code != "en"),
        "empty": sum(locales[code]["empty_count"] for code in shipping if code != "en"),
        "extra": sum(locales[code]["extra_count"] for code in shipping if code != "en"),
        "placeholder_mismatches": sum(
            locales[code]["placeholder_mismatch_count"] for code in shipping
        ),
        "template_mismatches": sum(
            locales[code]["template_mismatch_count"] for code in shipping
        ),
        "formula_mismatches": sum(
            locales[code]["formula_mismatch_count"] for code in shipping
        ),
        "untranslated_english": sum(
            locales[code]["untranslated_english_count"]
            for code in shipping
            if code != "en"
        ),
        "unused_keys": len(unused),
    }

    return {
        "schema": 1,
        "source": "app/assets/i18n/en.json",
        "manifest": "app/assets/i18n/locales.json",
        "default": manifest["default"],
        "shipping": shipping,
        "drafts": drafts,
        "totals": totals,
        "gate": {
            "clean": not shipping_problems,
            "problems": shipping_problems,
        },
        "locales": locales,
        "unused_keys": unused,
        "top_used_keys": top_used,
    }


def write_report(report: dict, path: pathlib.Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        json.dumps(report, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )


def main(argv: list[str] | None = None, *, root: pathlib.Path = ROOT) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        default=REPORT_REL,
        help=f"output path relative to the repository root (default: {REPORT_REL})",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="exit 1 unless every shipping locale is at the zero-debt gate",
    )
    parser.add_argument("--quiet", action="store_true", help="suppress summary")
    args = parser.parse_args(argv)

    report = build_report(root)
    out = pathlib.Path(args.out)
    if not out.is_absolute():
        out = root / out
    write_report(report, out)

    if not args.quiet:
        print(f"wrote {out.relative_to(root) if out.is_relative_to(root) else out}")
        for code in report["shipping"]:
            row = report["locales"][code]
            print(
                f"  {code}: {row['coverage_percent']:5.1f}% coverage; "
                f"missing {row['missing_count']}, extra {row['extra_count']}, "
                f"placeholders {row['placeholder_mismatch_count']}, "
                f"formulas {row['formula_mismatch_count']}, "
                f"English {row['untranslated_english_count']}"
            )
        print(
            "  totals: "
            + ", ".join(f"{key}={value}" for key, value in report["totals"].items())
        )
        if report["gate"]["problems"]:
            print("gate: NOT CLEAN")
            for problem in report["gate"]["problems"][:20]:
                print(f"  - {problem}")
        else:
            print("gate: CLEAN")

    if args.check and not report["gate"]["clean"]:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

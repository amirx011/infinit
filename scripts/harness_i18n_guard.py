#!/usr/bin/env python3
"""Machine-readable wrapper around the L0/L1c i18n guards.

The guards themselves live in ``python/tests/test_i18n_guard.py`` and run from
``scripts/audit/check_i18n.sh``.  This harness reuses their scan functions so
there is a single implementation, adds a JSON report for agents and CI, and
uses the shared harness exit codes:

    0  pass
    1  assertion / regression failure
    2  environment or setup error

Stale allowlist entries and a baseline above its recorded count both fail, the
same as the pytest guard.  The allowlist and the English fallback baseline are
shrink-only contracts; pass ``--json-out -`` to write the report to stdout.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
GUARD_PATH = ROOT / "python" / "tests" / "test_i18n_guard.py"
DEFAULT_REPORT = ROOT / "reports" / "harness_i18n_report.json"


def _load_guard():
    if not GUARD_PATH.is_file():
        raise FileNotFoundError(f"i18n guard not found: {GUARD_PATH}")
    spec = importlib.util.spec_from_file_location("infinit_i18n_guard", GUARD_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load i18n guard: {GUARD_PATH}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def build_report(guard) -> dict:
    leaks = guard.language_leak_report()
    baseline = guard.english_fallback_report()

    new_leaks = [
        {
            "file": path,
            "count": count,
            "allowlist_cap": cap,
            "samples": leaks["samples"].get(path, []),
        }
        for path, (count, cap) in sorted(leaks["grown"].items())
    ]
    stale = [
        {"file": path, "allowlist": cap, "actual": count}
        for path, (cap, count) in sorted(leaks["stale"].items())
    ]
    baseline_rows = {}
    baseline_problems: list[str] = []
    if baseline is not None:
        baseline_problems = list(baseline["problems"])
        for language, row in sorted(baseline["rows"].items()):
            baseline_rows[language] = {
                "actual": row["actual"],
                "baseline": row["baseline"],
                "delta": row["delta"],
                "untranslated_sample": row["keys"][:25],
            }

    problems = [f"{entry['file']}: new language leak" for entry in new_leaks]
    problems += [
        f"{entry['file']}: stale allowlist entry (allowlist {entry['allowlist']}, file {entry['actual']})"
        for entry in stale
    ]
    problems += baseline_problems

    return {
        "harness": "i18n_l0_guard",
        "status": "PASS" if not problems else "FAIL",
        "total_scanned_hits": sum(leaks["actual"].values()),
        "allowlist_entries": len(leaks["allowlist"]),
        "new_leaks_count": len(new_leaks),
        "stale_allowlist_count": len(stale),
        "new_leaks": new_leaks,
        "stale_allowlist_entries": [entry["file"] for entry in stale],
        "stale_allowlist": stale,
        "baseline": baseline_rows,
        "problems": problems,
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
        "--json-out",
        default=str(DEFAULT_REPORT.relative_to(ROOT)),
        help="report path relative to the repository root, or - for stdout",
    )
    parser.add_argument("--quiet", action="store_true", help="suppress stdout summary")
    args = parser.parse_args()

    try:
        guard = _load_guard()
        report = build_report(guard)
    except (OSError, RuntimeError) as error:
        print(f"[i18n Guard] SETUP ERROR: {error}", file=sys.stderr)
        return 2

    try:
        _write_report(report, args.json_out)
    except OSError as error:
        print(f"[i18n Guard] SETUP ERROR: cannot write report: {error}", file=sys.stderr)
        return 2

    if not args.quiet:
        print(
            "[i18n Guard] Status={status} | NewLeaks={leaks} | Stale={stale} "
            "| BaselineProblems={baseline}".format(
                status=report["status"],
                leaks=report["new_leaks_count"],
                stale=report["stale_allowlist_count"],
                baseline=len(report["problems"])
                - report["new_leaks_count"]
                - report["stale_allowlist_count"],
            )
        )
        for problem in report["problems"][:10]:
            print(f"  - {problem}")
        if len(report["problems"]) > 10:
            print(f"  ... and {len(report['problems']) - 10} more")
    return 0 if report["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())

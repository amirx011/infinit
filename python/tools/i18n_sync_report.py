#!/usr/bin/env python3
"""Report translation coverage per language, grouped by key category.

The source catalogue is ``app/assets/i18n/en.json``.  This tool answers the
question the audit left open: which keys are still missing in each of the four
European catalogues, and in which part of the product do they live?

Examples::

    python3 python/tools/i18n_sync_report.py
    python3 python/tools/i18n_sync_report.py --language de --category topic
    python3 python/tools/i18n_sync_report.py --markdown reports/i18n_sync.md

It is a report, not a gate: the gate is ``python/tests/test_i18n_guard.py``.
Use ``--check`` to make it exit non-zero when a catalogue is incomplete, for
example in a translation-progress job.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import sys
from collections import Counter

ROOT = pathlib.Path(__file__).resolve().parents[2]
I18N_DIR = ROOT / "app" / "assets" / "i18n"
LANGUAGES = ("en", "fa", "de", "es", "fr", "ru")
FALLBACK_LANGUAGES = ("de", "es", "fr", "ru")


def _load(language: str) -> dict[str, str]:
    path = I18N_DIR / f"{language}.json"
    if not path.is_file():
        raise SystemExit(f"missing catalogue: {path}")
    return json.loads(path.read_text(encoding="utf-8"))


def _category(key: str) -> str:
    return key.split(".", 1)[0] if "." in key else "(root)"


def _missing(english: dict[str, str], catalogue: dict[str, str]) -> list[str]:
    return [
        key
        for key in english
        if key not in catalogue or not str(catalogue[key]).strip()
    ]


def _report(languages: tuple[str, ...]) -> dict[str, list[str]]:
    english = _load("en")
    return {language: _missing(english, _load(language)) for language in languages}


def _print_table(missing: dict[str, list[str]]) -> None:
    english = _load("en")
    categories = sorted({_category(key) for key in english})
    counts = {
        language: Counter(_category(key) for key in keys)
        for language, keys in missing.items()
    }
    width = max(len(category) for category in categories + ["total"])
    header = f"{'category':<{width}}"
    for language in missing:
        header += f"  {language:>6}"
    print(header)
    print("-" * len(header))
    for category in categories:
        row = f"{category:<{width}}"
        for language in missing:
            row += f"  {counts[language].get(category, 0):>6}"
        print(row)
    total = f"{'total':<{width}}"
    for language in missing:
        total += f"  {len(missing[language]):>6}"
    print("-" * len(header))
    print(total)
    print()
    complete = len(english)
    for language in missing:
        covered = complete - len(missing[language])
        percent = 100.0 * covered / complete if complete else 100.0
        print(
            f"{language}: {covered}/{complete} keys ({percent:.1f}% complete, "
            f"{len(missing[language])} missing)"
        )


def _print_details(missing: dict[str, list[str]], category: str | None) -> None:
    for language, keys in missing.items():
        selected = [
            key for key in keys if category is None or _category(key) == category
        ]
        print(f"\n## {language} ({len(selected)} key(s))")
        for key in sorted(selected):
            print(f"  {key}")


def _markdown(missing: dict[str, list[str]]) -> str:
    english = _load("en")
    categories = sorted({_category(key) for key in english})
    counts = {
        language: Counter(_category(key) for key in keys)
        for language, keys in missing.items()
    }
    lines = ["# Translation coverage", ""]
    lines.append("| category | " + " | ".join(missing) + " |")
    lines.append("| --- | " + " | ".join("---:" for _ in missing) + " |")
    for category in categories:
        cells = [str(counts[language].get(category, 0)) for language in missing]
        lines.append(f"| {category} | " + " | ".join(cells) + " |")
    cells = [str(len(missing[language])) for language in missing]
    lines.append("| **total** | " + " | ".join(f"**{cell}**" for cell in cells) + " |")
    lines.append("")
    complete = len(english)
    for language in missing:
        covered = complete - len(missing[language])
        percent = 100.0 * covered / complete if complete else 100.0
        lines.append(
            f"- **{language}**: {covered}/{complete} keys "
            f"({percent:.1f}% complete)"
        )
    for language in missing:
        lines += ["", f"## Missing keys — {language}", ""]
        lines += [f"- `{key}`" for key in sorted(missing[language])]
    return "\n".join(lines) + "\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--language",
        action="append",
        choices=LANGUAGES,
        help="restrict the report to one language (repeatable)",
    )
    parser.add_argument(
        "--category",
        help="show detail only for this key prefix (for example topic or error)",
    )
    parser.add_argument("--details", action="store_true", help="list every key")
    parser.add_argument("--markdown", type=pathlib.Path, help="write a Markdown report")
    parser.add_argument(
        "--check",
        action="store_true",
        help="exit 1 when a requested catalogue still has missing keys",
    )
    args = parser.parse_args(argv)

    languages = tuple(args.language) if args.language else FALLBACK_LANGUAGES
    missing = _report(languages)

    _print_table(missing)
    if args.details or args.category or args.markdown:
        _print_details(missing, args.category)

    if args.markdown:
        args.markdown.parent.mkdir(parents=True, exist_ok=True)
        args.markdown.write_text(_markdown(missing), encoding="utf-8")
        print(f"\nwrote {args.markdown}")

    if args.check and any(missing.values()):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

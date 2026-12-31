#!/usr/bin/env python3
"""Stage suggested translations without touching shipping catalogues.

The tool selects missing/empty keys (and existing English prose) for the
selected locales, validates supplied suggestions for placeholders and math
formulas, and writes reviewable staging files:

    reports/i18n/suggested/<lang>.suggested.json

Suggested values are never loaded by the app.  A developer/LLM can supply a
JSON map (flat for one language, or keyed by language code) via --input or
stdin ("--input -").  Without input the tool writes the pending worklist.

Examples:
    python3 scripts/i18n/fill.py
    python3 scripts/i18n/fill.py --language de --input /tmp/de.json
    printf '%s' '{"de": {"ui.solve": "Lösen"}}' | python3 scripts/i18n/fill.py --language de --input -
"""

from __future__ import annotations

import argparse
import json
import pathlib
import sys

from common import (
    ROOT,
    collect_usage,
    default_language,
    english_prose,
    load_catalogue,
    manifest_entries,
    validate_translation,
)

DEFAULT_OUT_DIR = "reports/i18n/suggested"


def _needs(root: pathlib.Path, code: str, scope: str) -> list[str]:
    english = load_catalogue(root, "en")
    if english is None:
        raise SystemExit("missing source catalogue en.json")
    target = load_catalogue(root, code) or {}
    keys: list[str] = []
    for key, source in english.items():
        if key.startswith("__meta."):
            continue
        value = target.get(key)
        missing = value is None or not str(value).strip()
        english_copy = (
            not missing
            and key != "__meta.rtl"
            and value == source
            and english_prose(source)
        )
        if scope in ("all", "missing") and missing:
            keys.append(key)
        elif scope in ("all", "english") and english_copy:
            keys.append(key)
    return keys


def _ordered_keys(root: pathlib.Path, keys: list[str]) -> list[str]:
    english = load_catalogue(root, "en") or {}
    _used, counts = collect_usage(root, english.keys())
    return sorted(keys, key=lambda key: (-counts.get(key, 0), key))


def _read_input(path: str) -> object:
    if path == "-":
        raw = sys.stdin.read()
    else:
        source = pathlib.Path(path)
        if not source.is_file():
            raise SystemExit(f"missing input file: {source}")
        raw = source.read_text(encoding="utf-8")
    if not raw.strip():
        return {}
    try:
        return json.loads(raw)
    except json.JSONDecodeError as error:
        raise SystemExit(f"invalid input JSON: {error}") from error


def _extract_translations(
    payload: object,
    code: str,
    selected: list[str],
) -> dict[str, str]:
    """Accept flat one-language maps, {'translations': ...}, or {lang: {...}}."""
    if payload is None:
        return {}
    if not isinstance(payload, dict):
        raise SystemExit("translation input must be a JSON object")
    if not payload:
        return {}
    if set(payload) == {"translations"} and isinstance(payload["translations"], dict):
        payload = payload["translations"]
    values_are_strings = all(isinstance(value, str) for value in payload.values())
    if values_are_strings:
        if len(selected) != 1:
            raise SystemExit(
                "flat translation input needs exactly one --language; "
                "use {language: {key: value}} for multiple languages"
            )
        return {str(key): value for key, value in payload.items()}

    # Language-keyed input: every top-level key must be a selected language.
    if all(
        isinstance(value, dict) and key in selected
        for key, value in payload.items()
    ):
        entries = payload.get(code, {})
        if not isinstance(entries, dict):
            raise SystemExit(f"translations for {code} must be a JSON object")
        if not all(isinstance(value, str) for value in entries.values()):
            raise SystemExit(f"translations for {code} must be strings")
        return dict(entries)
    raise SystemExit(
        "translation input must be a flat {key: value} map for one language "
        "or {language: {key: value}}"
    )


def fill_language(
    root: pathlib.Path,
    code: str,
    *,
    supplied: dict[str, str] | None = None,
    out_dir: pathlib.Path | None = None,
    scope: str = "all",
    order: str = "usage",
    overwrite: bool = True,
) -> dict:
    """Write one staging file and return its metadata.

    Raises SystemExit on invalid input.  Never writes under app/assets.
    """
    entries = manifest_entries(root)
    codes = {entry.code for entry in entries}
    if code not in codes:
        raise SystemExit(f"{code} is not declared in locales.json")
    english = load_catalogue(root, "en")
    if english is None:
        raise SystemExit("missing source catalogue en.json")

    needed = _needs(root, code, scope)
    if order == "key":
        ordered = sorted(needed)
    else:
        ordered = _ordered_keys(root, needed)
    needed_set = set(needed)

    out_root = out_dir if out_dir is not None else root / DEFAULT_OUT_DIR
    if not out_root.is_absolute():
        out_root = root / out_root
    resolved = out_root.resolve()
    forbidden = (root / "app" / "assets").resolve()
    if resolved == forbidden or forbidden in resolved.parents:
        raise SystemExit(
            f"refusing to write staging under app/assets (would be bundled): {resolved}"
        )
    target_path = resolved / f"{code}.suggested.json"

    existing: dict[str, str] = {}
    if target_path.is_file():
        try:
            current = json.loads(target_path.read_text(encoding="utf-8"))
        except json.JSONDecodeError as error:
            raise SystemExit(f"invalid staging file {target_path}: {error}") from error
        if isinstance(current, dict) and isinstance(
            current.get("translations"), dict
        ):
            existing = {
                str(key): str(value)
                for key, value in current["translations"].items()
                if str(key) in needed_set and isinstance(value, str)
            }

    incoming = dict(supplied or {})
    problems: list[str] = []
    for key, value in incoming.items():
        if key not in english:
            problems.append(f"{key}: unknown key (not in en.json)")
            continue
        if key not in needed_set:
            problems.append(f"{key}: key is not pending for {code}")
            continue
        if not isinstance(value, str):
            problems.append(f"{key}: translation must be a string")
            continue
        for issue in validate_translation(english[key], value, language=code):
            problems.append(f"{key}: {issue}")
    if problems:
        raise SystemExit(
            f"invalid translations for {code}:\n" + "\n".join(problems[:50])
        )

    translations = dict(existing)
    for key, value in incoming.items():
        if overwrite or key not in translations:
            translations[key] = value
    pending = [key for key in ordered if key not in translations]
    payload = {
        "__staging": {
            "language": code,
            "source_language": default_language(root),
            "policy": "Review before promoting; never loaded or bundled by the app.",
            "pending_count": len(pending),
            "translated_count": len(translations),
        },
        "translations": {
            key: translations[key] for key in sorted(translations)
        },
        "pending": pending,
    }
    target_path.parent.mkdir(parents=True, exist_ok=True)
    target_path.write_text(
        json.dumps(payload, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    return {
        "language": code,
        "path": target_path,
        "pending": len(pending),
        "translated": len(translations),
    }


def _default_languages(root: pathlib.Path) -> list[str]:
    default = default_language(root)
    return [
        entry.code
        for entry in manifest_entries(root)
        if entry.status == "shipping" and entry.code != default
    ]


def main(argv: list[str] | None = None, *, root: pathlib.Path = ROOT) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--language",
        action="append",
        help="target locale code (repeatable; defaults to shipping non-default)",
    )
    parser.add_argument(
        "--input",
        help="translation JSON file, or - for stdin; omit for a pending worklist",
    )
    parser.add_argument(
        "--out-dir",
        default=DEFAULT_OUT_DIR,
        help=f"staging directory relative to root (default: {DEFAULT_OUT_DIR})",
    )
    parser.add_argument(
        "--scope",
        choices=("all", "missing", "english"),
        default="all",
        help="which debt to stage (default: missing/empty plus English prose)",
    )
    parser.add_argument(
        "--sort",
        choices=("usage", "key"),
        default="usage",
        help="pending order (default: most-referenced keys first)",
    )
    parser.add_argument(
        "--keep-existing",
        action="store_true",
        help="do not overwrite translations already present in staging",
    )
    args = parser.parse_args(argv)

    selected = args.language or _default_languages(root)
    for code in selected:
        if code not in {entry.code for entry in manifest_entries(root)}:
            raise SystemExit(f"{code} is not declared in locales.json")

    payload = _read_input(args.input) if args.input else None
    out_dir = pathlib.Path(args.out_dir)
    if not out_dir.is_absolute():
        out_dir = root / out_dir

    for code in selected:
        supplied = _extract_translations(payload, code, selected)
        result = fill_language(
            root,
            code,
            supplied=supplied,
            out_dir=out_dir,
            scope=args.scope,
            order=args.sort,
            overwrite=not args.keep_existing,
        )
        shown = result["path"]
        try:
            shown = shown.relative_to(root)
        except ValueError:
            pass
        print(
            f"{code}: {result['pending']} pending, "
            f"{result['translated']} staged -> {shown}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

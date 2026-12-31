#!/usr/bin/env python3
"""Generate compile-time Dart key constants from the English catalogue.

Usage:
    python3 scripts/i18n/gen_keys.py
    python3 scripts/i18n/gen_keys.py --check

`--check` compares the generated content with the checked-in file and exits
non-zero when it is stale, so CI catches keys added without regeneration.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
ENGLISH = ROOT / "app" / "assets" / "i18n" / "en.json"
TARGET = ROOT / "app" / "lib" / "src" / "shared" / "i18n" / "i18n_keys.g.dart"


def constant_name(key: str) -> str:
    """Map a dotted catalogue key to a stable Dart identifier."""
    name = key.replace(".", "_").lstrip("_")
    if not name or name[0].isdigit():
        name = "k_" + name
    return name


def render() -> str:
    catalogue = json.loads(ENGLISH.read_text(encoding="utf-8"))
    if not isinstance(catalogue, dict):
        raise SystemExit(f"{ENGLISH} must contain a JSON object")
    seen: dict[str, str] = {}
    lines = [
        "// GENERATED CODE - DO NOT EDIT BY HAND.",
        "// Source: app/assets/i18n/en.json",
        "// Regenerate: python3 scripts/i18n/gen_keys.py",
        "// ignore_for_file: constant_identifier_names",
        "",
        "/// Stable catalogue keys generated from the English source.",
        "///",
        "/// Pass these constants to `L10n.t` instead of raw strings so a typo",
        "/// fails analysis instead of reaching the UI as a missing key.",
        "abstract final class I18nKeys {",
    ]
    for key in sorted(catalogue):
        name = constant_name(key)
        other = seen.get(name)
        if other is not None:
            raise SystemExit(
                f"identifier collision: {key!r} and {other!r} both map to {name!r}"
            )
        seen[name] = key
        escaped = key.replace("\\", "\\\\").replace("'", "\\'")
        lines.append(f"  static const String {name} = '{escaped}';")
    lines.append("}")
    lines.append("")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check",
        action="store_true",
        help="fail when the generated Dart file is missing or stale",
    )
    args = parser.parse_args(argv)

    rendered = render()
    if args.check:
        current = TARGET.read_text(encoding="utf-8") if TARGET.is_file() else None
        if current != rendered:
            print(
                f"{TARGET.relative_to(ROOT)} is stale; run "
                "python3 scripts/i18n/gen_keys.py",
                file=sys.stderr,
            )
            return 1
        print(f"gen_keys: OK ({rendered.count('static const String')} keys)")
        return 0

    TARGET.parent.mkdir(parents=True, exist_ok=True)
    TARGET.write_text(rendered, encoding="utf-8")
    print(f"wrote {TARGET.relative_to(ROOT)} ({rendered.count('static const String')} keys)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

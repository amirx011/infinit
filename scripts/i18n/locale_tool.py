#!/usr/bin/env python3
"""Manage locale entries in the manifest.

Usage:
    python3 scripts/i18n/locale_tool.py add <code> [--english NAME]
        [--native NAME] [--rtl] [--order N]

`add` appends a `draft` manifest entry and writes a skeleton catalogue with
the `__meta.*` fields and empty values for every English key.  Draft locales
are never loaded by the app and never enter the shipping zero-debt gate; use
`fill.py` to stage translations and switch `status` to `shipping` only after
review and font/RTL QA.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re

from common import (
    ROOT,
    catalogue_path,
    load_catalogue,
    load_manifest,
    manifest_entries,
)

CODE_RE = re.compile(r"^[a-z]{2,3}(?:-[A-Za-z0-9]{2,8})*$")


def add_locale(
    root: pathlib.Path,
    code: str,
    *,
    english: str | None = None,
    native: str | None = None,
    rtl: bool = False,
    order: int | None = None,
) -> pathlib.Path:
    if not CODE_RE.fullmatch(code):
        raise SystemExit(f"invalid locale code: {code!r}")
    manifest = load_manifest(root)
    if any(entry.code == code for entry in manifest_entries(root)):
        raise SystemExit(f"locale {code!r} is already in the manifest")
    path = catalogue_path(root, code)
    if path.exists():
        raise SystemExit(f"catalogue already exists: {path}")
    english_catalogue = load_catalogue(root, "en")
    if english_catalogue is None:
        raise SystemExit("missing source catalogue: en.json")

    entries = manifest_entries(root)
    next_order = (
        order
        if order is not None
        else max((entry.order for entry in entries), default=-1) + 1
    )
    if any(entry.order == next_order for entry in entries):
        raise SystemExit(f"locale order {next_order} is already used")
    payload = {
        "code": code,
        "english": english or code,
        "native": native or code,
        "rtl": bool(rtl),
        "order": next_order,
        "status": "draft",
    }
    manifest["locales"].append(payload)
    manifest_path = root / "app" / "assets" / "i18n" / "locales.json"
    manifest_path.write_text(
        json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )

    catalogue: dict[str, str] = {
        "__meta.english_name": payload["english"],
        "__meta.native_name": payload["native"],
        "__meta.order": str(next_order),
        "__meta.rtl": "true" if payload["rtl"] else "false",
    }
    for key in sorted(english_catalogue):
        if key.startswith("__meta."):
            continue
        catalogue[key] = ""
    path.write_text(
        json.dumps(catalogue, indent=1, ensure_ascii=False, sort_keys=True)
        + "\n",
        encoding="utf-8",
    )
    return path


def main(argv: list[str] | None = None, *, root: pathlib.Path = ROOT) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    subparsers = parser.add_subparsers(dest="command", required=True)
    add = subparsers.add_parser("add", help="add a draft locale skeleton")
    add.add_argument("code", help="BCP-47 style locale code, e.g. ja")
    add.add_argument("--english", help="English display name (default: code)")
    add.add_argument("--native", help="native display name (default: code)")
    add.add_argument("--rtl", action="store_true", help="right-to-left script")
    add.add_argument("--order", type=int, help="manifest display order")
    args = parser.parse_args(argv)

    if args.command == "add":
        path = add_locale(
            pathlib.Path(root),
            args.code,
            english=args.english,
            native=args.native,
            rtl=args.rtl,
            order=args.order,
        )
        print(f"added draft locale {args.code}: {path.name} + manifest entry")
        return 0
    return 2


if __name__ == "__main__":
    raise SystemExit(main())

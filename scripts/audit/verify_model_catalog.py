#!/usr/bin/env python3
"""Verify the shipped model catalogue and its Dart mirror.

The catalogue asset is the source of truth for Settings -> Math Reasoning
Models.  This guard checks the JSON schema, that every entry is pinned to an
immutable Hugging Face commit with a SHA-256 and matching URL, and that the
compile-time `kModelCatalog` mirror in Dart stays in lock-step.  Pass
`--online` to also confirm each commit, file size and LFS SHA-256 against the
Hugging Face API.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys
import urllib.error
import urllib.request
from typing import Any

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEFAULT_CATALOG = ROOT / "app" / "assets" / "assistant" / "model_catalog.json"
DEFAULT_DART = (
    ROOT
    / "app"
    / "lib"
    / "src"
    / "features"
    / "assistant"
    / "catalog"
    / "model_catalog.dart"
)

REVISION_RE = re.compile(r"^[0-9a-f]{40}$")
SHA256_RE = re.compile(r"^[0-9a-f]{64}$")
REPO_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._-]*/[A-Za-z0-9][A-Za-z0-9._-]*$")
QUANTIZATIONS = (
    "UD-Q4_K_XL",
    "Q4_K_XL",
    "IQ4_XS",
    "IQ4_NL",
    "Q4_K_M",
    "Q4_K_S",
    "Q5_K_M",
    "Q5_K_S",
    "Q6_K",
    "Q8_0",
    "Q4_0",
    "Q3_K_M",
    "Q3_K_S",
    "Q2_K",
)

REQUIRED_STRING_FIELDS = (
    "id",
    "name",
    "tier",
    "repo",
    "filename",
    "revision",
    "download_url",
    "sha256",
    "license",
)
REQUIRED_INT_FIELDS = (
    "size_bytes",
    "approx_size_mb",
    "min_ram_mb",
    "recommended_ctx",
    "quality_rank",
)
REQUIRED_BOOL_FIELDS = ("supports_tool_calling",)
THINKING_MODES = ("none", "hybrid_qwen", "always_think", "gemma_thought")

# Tier 4 policy: never hardcode model-specific exceptions.  Only reject
# unusable placeholders; every other non-empty open-weight license is valid
# and is surfaced with an upstream terms notice in the Model Manager UI.
DENYLISTED_LICENSE_VALUES = frozenset({"", "UNKNOWN", "TBD", "ALL RIGHTS RESERVED"})
PERMISSIVE_MODEL_LICENSES = frozenset({"Apache-2.0", "MIT", "BSD-3-Clause"})


class CatalogError(Exception):
    """Raised when the catalogue or mirror is malformed."""


def classify_license(license_value: str) -> str:
    """Return ``permissive`` or ``notice_required`` for a Tier 4 model."""
    value = license_value.strip()
    normalized = " ".join(value.split()).upper()
    if not value or normalized in DENYLISTED_LICENSE_VALUES:
        raise CatalogError(f"license must not be blank or denylisted: {license_value!r}")
    if value in PERMISSIVE_MODEL_LICENSES:
        return "permissive"
    return "notice_required"


def _resolve_quantization(filename: str) -> str:
    upper = filename.upper()
    for quant in QUANTIZATIONS:
        if quant in upper:
            return quant
    return ""


def _expected_url(host: str, repo: str, revision: str, filename: str) -> str:
    return f"https://{host}/{repo}/resolve/{revision}/{filename}"


def _is_int(value: Any) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def validate_catalog_document(document: Any, *, source: str = "catalog") -> list[dict[str, Any]]:
    """Validate the JSON document and return its normalized model entries."""
    if not isinstance(document, dict):
        raise CatalogError(f"{source}: root must be an object")
    if document.get("schema_version") != 1:
        raise CatalogError(f"{source}: schema_version must be 1")
    host = document.get("default_hf_host")
    if not isinstance(host, str) or not host.strip() or "/" in host or "://" in host:
        raise CatalogError(f"{source}: default_hf_host must be a bare hostname")
    host = host.strip().lower()
    raw_models = document.get("models")
    if not isinstance(raw_models, list) or not raw_models:
        raise CatalogError(f"{source}: models must be a non-empty list")

    problems: list[str] = []
    seen: set[str] = set()
    models: list[dict[str, Any]] = []
    for index, raw in enumerate(raw_models):
        where = f"{source}: models[{index}]"
        if not isinstance(raw, dict):
            problems.append(f"{where}: entry must be an object")
            continue
        model_id = raw.get("id")
        if not isinstance(model_id, str) or not model_id.strip():
            problems.append(f"{where}: id is required")
            continue
        where = f"{source}: {model_id}"
        if model_id in seen:
            problems.append(f"{where}: duplicate id")
            continue
        seen.add(model_id)

        for field in REQUIRED_STRING_FIELDS:
            value = raw.get(field)
            if not isinstance(value, str) or not value.strip():
                problems.append(f"{where}: {field} must be a non-empty string")
        license_value = raw.get("license")
        if isinstance(license_value, str) and license_value.strip():
            try:
                classify_license(license_value)
            except CatalogError:
                problems.append(
                    f"{where}: license must not be a placeholder or denylisted value "
                    f"({license_value!r})"
                )
        for field in REQUIRED_INT_FIELDS:
            value = raw.get(field)
            if not _is_int(value) or value <= 0:
                problems.append(f"{where}: {field} must be a positive integer")
        for field in REQUIRED_BOOL_FIELDS:
            if not isinstance(raw.get(field), bool):
                problems.append(f"{where}: {field} must be a boolean")
        if raw.get("thinking_mode") not in THINKING_MODES:
            problems.append(
                f"{where}: thinking_mode must be one of {', '.join(THINKING_MODES)}"
            )
        languages = raw.get("languages")
        if (
            not isinstance(languages, list)
            or not languages
            or any(not isinstance(item, str) or not item.strip() for item in languages)
        ):
            problems.append(f"{where}: languages must be a non-empty list of strings")
        if problems and any(problem.startswith(where + ":") for problem in problems):
            # Keep reporting field errors, but skip cross-field checks for a
            # structurally broken entry.
            continue

        repo = raw["repo"]
        filename = raw["filename"]
        revision = raw["revision"]
        sha256 = raw["sha256"]
        if not REPO_RE.match(repo):
            problems.append(f"{where}: repo must be owner/name")
        if not filename.lower().endswith(".gguf"):
            problems.append(f"{where}: filename must end in .gguf")
        if "mmproj" in filename.lower():
            problems.append(f"{where}: vision projector files are not chat models")
        if not REVISION_RE.match(revision):
            problems.append(
                f"{where}: revision must be a pinned 40-character lowercase commit"
            )
        if not SHA256_RE.match(sha256):
            problems.append(f"{where}: sha256 must be 64 lowercase hex characters")
        expected_url = _expected_url(host, repo, revision, filename)
        if raw["download_url"] != expected_url:
            problems.append(
                f"{where}: download_url must be {expected_url!r}, "
                f"got {raw['download_url']!r}"
            )
        if _is_int(raw.get("size_bytes")) and _is_int(raw.get("approx_size_mb")):
            expected_mb = round(raw["size_bytes"] / (1024 * 1024))
            if raw["approx_size_mb"] != expected_mb:
                problems.append(
                    f"{where}: approx_size_mb must be {expected_mb} for "
                    f"size_bytes={raw['size_bytes']}"
                )
        if _resolve_quantization(filename) == "":
            problems.append(f"{where}: filename does not name a known quantization")

        models.append(
            {
                "id": model_id,
                "name": raw["name"],
                "url": raw["download_url"],
                "sha256": sha256,
                "sizeBytes": raw["size_bytes"],
                "minRamMb": raw["min_ram_mb"],
                "contextLength": raw["recommended_ctx"],
                "qualityRank": raw["quality_rank"],
                "quantization": _resolve_quantization(filename),
                "tier": raw["tier"],
                "repo": repo,
                "filename": filename,
                "revision": revision,
                "supportsToolCalling": raw["supports_tool_calling"],
                "thinkingMode": raw["thinking_mode"],
                "languages": list(raw["languages"]),
                "license": raw["license"],
            }
        )

    ranks = [model["qualityRank"] for model in models]
    if len(set(ranks)) != len(ranks):
        problems.append(f"{source}: quality_rank values must be unique")
    if sorted(ranks) != list(range(1, len(ranks) + 1)):
        problems.append(
            f"{source}: quality_rank values must be exactly 1..{len(ranks)}"
        )

    if problems:
        raise CatalogError("\n".join(problems))
    return models


def load_catalog(path: pathlib.Path) -> tuple[dict[str, Any], list[dict[str, Any]]]:
    try:
        text = path.read_text(encoding="utf-8")
    except OSError as error:
        raise CatalogError(f"{path}: cannot read catalogue: {error}") from error
    try:
        document = json.loads(text)
    except json.JSONDecodeError as error:
        raise CatalogError(f"{path}: invalid JSON: {error}") from error
    return document, validate_catalog_document(document, source=str(path))


def _extract_const_blocks(source: str) -> list[str]:
    marker = "const List<ModelSpec> kModelCatalog = <ModelSpec>["
    start = source.find(marker)
    if start < 0:
        raise CatalogError("Dart mirror: kModelCatalog declaration not found")
    index = start + len(marker)
    blocks: list[str] = []
    while index < len(source):
        next_model = source.find("ModelSpec(", index)
        closing = source.find("];", index)
        if next_model < 0 or (closing >= 0 and closing < next_model):
            break
        cursor = next_model + len("ModelSpec(")
        depth = 1
        in_string = False
        quote = ""
        escaped = False
        while cursor < len(source) and depth > 0:
            char = source[cursor]
            if in_string:
                if escaped:
                    escaped = False
                elif char == "\\":
                    escaped = True
                elif char == quote:
                    in_string = False
            else:
                if char in ("'", '"'):
                    in_string = True
                    quote = char
                elif char == "(":
                    depth += 1
                elif char == ")":
                    depth -= 1
            cursor += 1
        if depth != 0:
            raise CatalogError("Dart mirror: unterminated ModelSpec entry")
        blocks.append(source[next_model + len("ModelSpec(") : cursor - 1])
        index = cursor
    if not blocks:
        raise CatalogError("Dart mirror: kModelCatalog has no entries")
    return blocks


def _string_field(block: str, name: str, where: str) -> str:
    match = re.search(rf"\b{re.escape(name)}:\s*'([^']*)'", block)
    if not match:
        raise CatalogError(f"{where}: missing string field {name}")
    return match.group(1)


def _int_field(block: str, name: str, where: str) -> int:
    match = re.search(rf"\b{re.escape(name)}:\s*(-?\d+)", block)
    if not match:
        raise CatalogError(f"{where}: missing integer field {name}")
    return int(match.group(1))


def _bool_field(block: str, name: str, where: str, default: bool) -> bool:
    match = re.search(rf"\b{re.escape(name)}:\s*(true|false)", block)
    if not match:
        return default
    return match.group(1) == "true"


def parse_dart_mirror(path: pathlib.Path) -> list[dict[str, Any]]:
    try:
        source = path.read_text(encoding="utf-8")
    except OSError as error:
        raise CatalogError(f"{path}: cannot read Dart mirror: {error}") from error
    models: list[dict[str, Any]] = []
    for index, block in enumerate(_extract_const_blocks(source)):
        model_id = _string_field(block, "id", f"Dart mirror[{index}]")
        where = f"Dart mirror: {model_id}"
        languages_match = re.search(r"\blanguages:\s*\[([^\]]*)\]", block)
        if not languages_match:
            raise CatalogError(f"{where}: missing languages field")
        languages = re.findall(r"'([^']*)'", languages_match.group(1))
        models.append(
            {
                "id": model_id,
                "name": _string_field(block, "name", where),
                "url": _string_field(block, "url", where),
                "sha256": _string_field(block, "sha256", where),
                "sizeBytes": _int_field(block, "sizeBytes", where),
                "minRamMb": _int_field(block, "minRamMb", where),
                "contextLength": _int_field(block, "contextLength", where),
                "qualityRank": _int_field(block, "qualityRank", where),
                "quantization": _string_field(block, "quantization", where),
                "tier": _string_field(block, "tier", where),
                "repo": _string_field(block, "repo", where),
                "filename": _string_field(block, "filename", where),
                "revision": _string_field(block, "revision", where),
                "supportsToolCalling": _bool_field(
                    block, "supportsToolCalling", where, True
                ),
                "thinkingMode": _string_field(block, "thinkingMode", where),
                "languages": languages,
                "license": _string_field(block, "license", where),
            }
        )
    return models


def compare_mirror(
    catalog_models: list[dict[str, Any]], mirror_models: list[dict[str, Any]]
) -> None:
    problems: list[str] = []
    if len(catalog_models) != len(mirror_models):
        problems.append(
            f"mirror length {len(mirror_models)} != catalogue length "
            f"{len(catalog_models)}"
        )
    by_id = {model["id"]: model for model in mirror_models}
    for model in catalog_models:
        other = by_id.get(model["id"])
        if other is None:
            problems.append(f"mirror is missing {model['id']}")
            continue
        for field, value in model.items():
            if other.get(field) != value:
                problems.append(
                    f"mirror {model['id']}.{field}: expected {value!r}, "
                    f"got {other.get(field)!r}"
                )
    catalog_ids = {model["id"] for model in catalog_models}
    for model in mirror_models:
        if model["id"] not in catalog_ids:
            problems.append(f"mirror has extra entry {model['id']}")
    if problems:
        raise CatalogError("\n".join(problems))


def _fetch_json(url: str, timeout: float) -> Any:
    request = urllib.request.Request(
        url,
        headers={"User-Agent": "infinit-model-catalog-verify/1"},
    )
    with urllib.request.urlopen(request, timeout=timeout) as response:
        return json.loads(response.read().decode("utf-8"))


def verify_online(
    catalog_models: list[dict[str, Any]], *, timeout: float = 30.0
) -> list[str]:
    """Check pinned commits, file sizes and LFS hashes against Hugging Face."""
    problems: list[str] = []
    for model in catalog_models:
        repo = model["repo"]
        revision = model["revision"]
        where = f"online: {model['id']}"
        try:
            # Resolve the pinned commit itself rather than comparing against
            # the moving `main` tip: upstream may advance while the pinned
            # commit stays immutable and valid.
            meta = _fetch_json(
                f"https://huggingface.co/api/models/{repo}/revision/{revision}",
                timeout,
            )
            if not isinstance(meta, dict):
                problems.append(f"{where}: unexpected model metadata")
                continue
            commit = meta.get("sha")
            if commit != revision:
                problems.append(
                    f"{where}: revision {revision!r} resolved to {commit!r}"
                )
            tree = _fetch_json(
                f"https://huggingface.co/api/models/{repo}/tree/{revision}",
                timeout,
            )
            if not isinstance(tree, list):
                problems.append(f"{where}: unexpected tree response")
                continue
            entry = next(
                (
                    item
                    for item in tree
                    if isinstance(item, dict) and item.get("path") == model["filename"]
                ),
                None,
            )
            if entry is None:
                problems.append(
                    f"{where}: {model['filename']} is missing at {revision}"
                )
                continue
            size = entry.get("size")
            if size != model["sizeBytes"]:
                problems.append(
                    f"{where}: size is {size!r}, catalogue has {model['sizeBytes']}"
                )
            oid = (entry.get("lfs") or {}).get("oid")
            if isinstance(oid, str):
                oid = oid.removeprefix("sha256:")
                if oid != model["sha256"]:
                    problems.append(
                        f"{where}: LFS SHA-256 is {oid!r}, catalogue has "
                        f"{model['sha256']!r}"
                    )
            else:
                problems.append(f"{where}: {model['filename']} has no LFS SHA-256")
        except (urllib.error.URLError, TimeoutError, OSError, ValueError) as error:
            problems.append(f"{where}: network/API error: {error}")
    return problems


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", type=pathlib.Path, default=DEFAULT_CATALOG)
    parser.add_argument("--dart", type=pathlib.Path, default=DEFAULT_DART)
    parser.add_argument(
        "--online",
        action="store_true",
        help="also verify commit, size and SHA-256 against the Hugging Face API",
    )
    parser.add_argument("--timeout", type=float, default=30.0)
    args = parser.parse_args(argv)

    try:
        _, catalog_models = load_catalog(args.catalog)
        mirror_models = parse_dart_mirror(args.dart)
        compare_mirror(catalog_models, mirror_models)
    except CatalogError as error:
        print(f"verify_model_catalog: {error}", file=sys.stderr)
        return 1

    if args.online:
        problems = verify_online(catalog_models, timeout=args.timeout)
        if problems:
            print("\n".join(f"verify_model_catalog: {problem}" for problem in problems),
                  file=sys.stderr)
            return 1

    suffix = " (online verified)" if args.online else ""
    print(f"verify_model_catalog: OK ({len(catalog_models)} models){suffix}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

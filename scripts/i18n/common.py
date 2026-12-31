#!/usr/bin/env python3
"""Shared helpers for the development-time i18n tools.

Nothing here ships in the app.  The manifest (`app/assets/i18n/locales.json`)
decides which catalogues are shipping; `en.json` is the source of truth.
"""

from __future__ import annotations

import json
import pathlib
import re
from collections import Counter
from dataclasses import dataclass
from typing import Iterable

ROOT = pathlib.Path(__file__).resolve().parents[2]
I18N_DIR = ROOT / "app" / "assets" / "i18n"
MANIFEST = I18N_DIR / "locales.json"
GENERATED_KEYS = ROOT / "app" / "lib" / "src" / "shared" / "i18n" / "i18n_keys.g.dart"

PLACEHOLDER = re.compile(r"\{([A-Za-z_][A-Za-z0-9_]*)\}")
MATH_SPAN = re.compile(r"\$\$[\s\S]+?\$\$|\$[\s\S]+?\$")
SUPERSCRIPT = re.compile(r"[\^_]\{[^{}]*\}")
IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
EXACT_PLURAL_SELECTOR = re.compile(r"^=[+-]?\d+$")
SELECT_SELECTOR = re.compile(r"^[A-Za-z0-9_.-]+$")
PLURAL_SELECTORS = ("zero", "one", "two", "few", "many", "other")
_REQUIRED_PLURAL_CATEGORIES = {
    "ru": ("one", "few", "many", "other"),
}
_DEFAULT_PLURAL_CATEGORIES = ("one", "other")
DOTTED_KEY_CALL = re.compile(
    r"(?<![A-Za-z0-9_])t\(\s*'([a-z][a-z0-9_]*(?:\.[a-z0-9_]+)+)'"
)
DART_KEY = re.compile(
    r"'((?:nav|note|ui|topic|theorem|study|step|check|error|plot|ode|"
    r"assistant|scan|warning|assumption|cur|linalg)\.[a-z][a-z0-9_.]*)'"
)
GENERATED_LINE = re.compile(r"static const String ([A-Za-z0-9_]+) = '([^']*)';")
ENGINE_KEY = re.compile(
    r'"((?:ode|step|check|error|note|ui|plot|topic|warning|assumption|linalg)'
    r'\.[a-z][a-z0-9_.]*)"'
)
FAILURE_CODE = re.compile(
    r'(?:errorCode\s*=\s*|codedFailure\s*\(\s*'
    r'|failCode\s*\(\s*(?:r\s*,\s*)?|EngineError\s*\(\s*)"([a-z0-9_]+)"'
)
STEP_TITLE_KEY = re.compile(r'"step\.title\.([a-z0-9_]+)"')

DYNAMIC_KEY_PREFIXES = (
    "ui.type.",
    "ui.method.",
    "ui.law.",
    "ui.side.",
    "ui.why.",
    "topic.",
    "theorem.",
    "study.",
    "cur.",
    "nav.",
    "validation.",
    "step.note.origin_",
    "__meta.",
)
STUDY_PREFIX = re.compile(
    r"study\.[a-z_]+(?:\.example\.\d+(?:\.step\.\d+)?|\.step\.\d+)"
)

# The L2 guard excludes fixture-only keys from its unused warning.
SKIP_DIRS = {
    ".dart_tool",
    ".git",
    ".venv",
    "build",
    "node_modules",
    "__pycache__",
}


@dataclass(frozen=True)
class LocaleEntry:
    code: str
    english: str
    native: str
    rtl: bool
    order: int
    status: str

    @property
    def is_shipping(self) -> bool:
        return self.status == "shipping"


def load_manifest(root: pathlib.Path = ROOT) -> dict:
    path = root / "app" / "assets" / "i18n" / "locales.json"
    if not path.is_file():
        raise SystemExit(f"missing locale manifest: {path}")
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as error:
        raise SystemExit(f"invalid {path}: {error}") from error
    _validate_manifest(data, path)
    return data


def manifest_entries(root: pathlib.Path = ROOT) -> list[LocaleEntry]:
    data = load_manifest(root)
    return [
        LocaleEntry(
            code=entry["code"],
            english=entry["english"],
            native=entry["native"],
            rtl=bool(entry["rtl"]),
            order=int(entry["order"]),
            status=entry["status"],
        )
        for entry in data["locales"]
    ]


def _validate_manifest(data: object, path: pathlib.Path) -> None:
    if not isinstance(data, dict):
        raise SystemExit(f"{path}: manifest must be a JSON object")
    default = data.get("default")
    if not isinstance(default, str) or not default:
        raise SystemExit(f"{path}: manifest needs a default language")
    entries = data.get("locales")
    if not isinstance(entries, list) or not entries:
        raise SystemExit(f"{path}: manifest needs a non-empty locales list")
    seen: set[str] = set()
    for entry in entries:
        if not isinstance(entry, dict):
            raise SystemExit(f"{path}: every locale entry must be an object")
        code = entry.get("code")
        if not isinstance(code, str) or not code:
            raise SystemExit(f"{path}: every locale entry needs a code")
        if code in seen:
            raise SystemExit(f"{path}: duplicate locale code {code}")
        seen.add(code)
        status = entry.get("status")
        if status not in ("shipping", "draft"):
            raise SystemExit(f"{path}: {code} status must be shipping or draft")
        for field in ("english", "native"):
            if not isinstance(entry.get(field), str) or not entry[field]:
                raise SystemExit(f"{path}: {code} needs a non-empty {field}")
        if not isinstance(entry.get("rtl"), bool):
            raise SystemExit(f"{path}: {code} rtl must be boolean")
        if not isinstance(entry.get("order"), int) or isinstance(
            entry.get("order"), bool
        ):
            raise SystemExit(f"{path}: {code} order must be an integer")
    if not any(
        entry["code"] == default and entry["status"] == "shipping"
        for entry in entries
    ):
        raise SystemExit(f"{path}: default locale {default!r} must ship")


def shipping_codes(root: pathlib.Path = ROOT) -> list[str]:
    entries = [entry for entry in manifest_entries(root) if entry.is_shipping]
    entries.sort(key=lambda entry: (entry.order, entry.code))
    return [entry.code for entry in entries]


def draft_codes(root: pathlib.Path = ROOT) -> list[str]:
    return sorted(
        entry.code for entry in manifest_entries(root) if entry.status == "draft"
    )


def default_language(root: pathlib.Path = ROOT) -> str:
    return str(load_manifest(root)["default"])


def catalogue_path(root: pathlib.Path, code: str) -> pathlib.Path:
    return root / "app" / "assets" / "i18n" / f"{code}.json"


def load_catalogue(root: pathlib.Path, code: str) -> dict[str, str] | None:
    path = catalogue_path(root, code)
    if not path.is_file():
        return None
    data = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise SystemExit(f"{path} must contain a JSON object")
    return {str(key): str(value) for key, value in data.items()}


def load_catalogues(root: pathlib.Path = ROOT) -> dict[str, dict[str, str]]:
    out: dict[str, dict[str, str]] = {}
    for code in shipping_codes(root):
        catalogue = load_catalogue(root, code)
        if catalogue is not None:
            out[code] = catalogue
    return out


@dataclass
class TemplateInfo:
    placeholders: set[str]
    plural_selectors: dict[str, set[str]]
    select_selectors: dict[str, set[str]]
    errors: list[str]


class _TemplateError(ValueError):
    pass


def _mask_literals(value: str) -> str:
    def blank(match: re.Match[str]) -> str:
        return " " * len(match.group(0))

    text = MATH_SPAN.sub(blank, str(value))
    return SUPERSCRIPT.sub(blank, text)


def _skip_space(text: str, index: int, end: int) -> int:
    while index < end and text[index].isspace():
        index += 1
    return index


def _find_close_brace(text: str, open_index: int, end: int) -> int:
    depth = 0
    index = open_index
    while index < end:
        char = text[index]
        if char == "\\":
            index += 2
            continue
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return index
        index += 1
    return -1


def _parse_expression(
    text: str, start: int, end: int
) -> tuple[str, str, tuple[tuple[str, str], ...], int] | None:
    index = start + 1
    name_match = IDENTIFIER.match(text, index, end)
    if name_match is None:
        return None
    name = name_match.group(0)
    index = name_match.end()
    if index < end and text[index] == "}":
        return name, "arg", (), index + 1
    index = _skip_space(text, index, end)
    if index >= end or text[index] != ",":
        return None
    index = _skip_space(text, index + 1, end)
    kind_match = IDENTIFIER.match(text, index, end)
    if kind_match is None:
        raise _TemplateError("malformed message expression")
    kind = kind_match.group(0)
    if kind not in ("plural", "select"):
        raise _TemplateError(f"unsupported message expression type {kind!r}")
    index = _skip_space(text, kind_match.end(), end)
    if index >= end or text[index] != ",":
        raise _TemplateError(f"expected ',' after {kind!r}")
    index += 1
    forms: list[tuple[str, str]] = []
    seen: set[str] = set()
    while True:
        index = _skip_space(text, index, end)
        if index >= end:
            raise _TemplateError(f"unterminated {kind} expression")
        if text[index] == "}":
            if not forms:
                raise _TemplateError(f"empty {kind} expression")
            break
        selector_start = index
        while (
            index < end
            and not text[index].isspace()
            and text[index] not in "{},}"
        ):
            index += 1
        selector = text[selector_start:index]
        if not selector:
            raise _TemplateError(f"malformed {kind} selector")
        if kind == "plural":
            if not (
                EXACT_PLURAL_SELECTOR.fullmatch(selector)
                or selector in PLURAL_SELECTORS
            ):
                raise _TemplateError(f"invalid plural selector {selector!r}")
        elif not SELECT_SELECTOR.fullmatch(selector):
            raise _TemplateError(f"invalid select selector {selector!r}")
        if selector in seen:
            raise _TemplateError(f"duplicate {kind} selector {selector!r}")
        seen.add(selector)
        index = _skip_space(text, index, end)
        if index >= end or text[index] != "{":
            raise _TemplateError(f"missing body for {kind} selector {selector!r}")
        body_end = _find_close_brace(text, index, end)
        if body_end < 0:
            raise _TemplateError(f"unterminated {kind} branch {selector!r}")
        forms.append((selector, text[index + 1 : body_end]))
        index = body_end + 1
    if "other" not in seen:
        raise _TemplateError(f"{kind} expression needs an 'other' branch")
    return name, kind, tuple(forms), index + 1


def _collect_template(text: str, start: int, end: int, info: TemplateInfo) -> None:
    index = start
    while index < end:
        if text[index] != "{":
            index += 1
            continue
        try:
            parsed = _parse_expression(text, index, end)
        except _TemplateError as error:
            info.errors.append(f"{error} at offset {index}")
            return
        if parsed is None:
            index += 1
            continue
        name, kind, forms, next_index = parsed
        info.placeholders.add(name)
        if kind == "plural":
            info.plural_selectors.setdefault(name, set()).update(
                selector for selector, _ in forms if not selector.startswith("=")
            )
        elif kind == "select":
            info.select_selectors.setdefault(name, set()).update(
                selector for selector, _ in forms
            )
        else:
            index = next_index
            continue
        for _, body in forms:
            _collect_template(body, 0, len(body), info)
        index = next_index


def inspect_template(value: str) -> TemplateInfo:
    info = TemplateInfo(set(), {}, {}, [])
    masked = _mask_literals(value)
    _collect_template(masked, 0, len(masked), info)
    return info


def _template_variants(text: str, start: int = 0, end: int | None = None) -> list[str]:
    """One literal rendering per plural/select branch combination."""
    if end is None:
        end = len(text)
    variants = [""]
    index = start
    literal_start = start
    while index < end:
        if text[index] != "{":
            index += 1
            continue
        try:
            parsed = _parse_expression(text, index, end)
        except _TemplateError:
            index += 1
            continue
        if parsed is None:
            index += 1
            continue
        literal = text[literal_start:index]
        variants = [prefix + literal for prefix in variants]
        _name, kind, forms, next_index = parsed
        if kind != "arg":
            branches: list[str] = []
            for _, body in forms:
                branches.extend(_template_variants(body))
            variants = [
                prefix + branch for prefix in variants for branch in branches
            ]
        index = next_index
        literal_start = next_index
    trailing = text[literal_start:end]
    return [prefix + trailing for prefix in variants]


def placeholders(value: str) -> set[str]:
    return inspect_template(value).placeholders


def required_plural_categories(language: str) -> tuple[str, ...]:
    base = str(language).replace("_", "-").split("-")[0].lower()
    return _REQUIRED_PLURAL_CATEGORIES.get(base, _DEFAULT_PLURAL_CATEGORIES)


def template_problems(value: str, language: str | None = None) -> list[str]:
    """Validate plural/select message syntax for a catalogue value."""
    info = inspect_template(value)
    problems = list(info.errors)
    if language:
        required = required_plural_categories(language)
        for name, selectors in sorted(info.plural_selectors.items()):
            missing = [category for category in required if category not in selectors]
            if missing:
                problems.append(
                    f"plural {name!r} missing categories {missing} for {language}"
                )
    return problems


def message_problems(
    source: str, translation: str, language: str | None = None
) -> list[str]:
    """Structure problems between an English message and its translation."""
    problems = template_problems(translation, language)
    source_info = inspect_template(source)
    target_info = inspect_template(translation)
    for name in sorted(source_info.plural_selectors):
        if name not in target_info.plural_selectors:
            problems.append(f"plural expression for {name!r} is missing")
    for name, selectors in sorted(source_info.select_selectors.items()):
        target_selectors = target_info.select_selectors.get(name)
        if target_selectors is None:
            problems.append(f"select expression for {name!r} is missing")
            continue
        missing = sorted(selectors - target_selectors)
        if missing:
            problems.append(f"select {name!r} missing branches {missing}")
    return problems


def formula_spans(value: str) -> list[str]:
    return MATH_SPAN.findall(str(value))


def formula_tokens(value: str) -> Counter:
    """All protected math fragments: dollar spans and bare super/subscripts."""
    text = str(value)
    tokens = MATH_SPAN.findall(text)
    outside = MATH_SPAN.sub("", text)
    tokens.extend(SUPERSCRIPT.findall(outside))
    return Counter(tokens)


IDENTIFIER_LIST_ITEM = re.compile(r"[a-z][a-z0-9_]*")


def english_prose(value: str) -> bool:
    """True when a value carries a translatable English sentence.

    Formulas, placeholders, ICU keywords, identifier lists and single-word
    labels or proper names that are spelled the same in a target language are
    not prose.  A sentence needs at least two alphabetic words and one
    lowercase word (for example ``Open file``), which leaves ``Runge-Kutta``,
    ``Tokyo Night`` and ``Gauss-Seidel`` alone.  Plural branches are judged
    separately so that ``one {{n} point} other {{n} points}`` is not mistaken
    for an English sentence when both words are also valid French.
    """
    for variant in _template_variants(_mask_literals(str(value))):
        text = PLACEHOLDER.sub(" ", variant)
        items = [item.strip() for item in text.split(",") if item.strip()]
        if len(items) >= 3 and all(
            IDENTIFIER_LIST_ITEM.fullmatch(item) for item in items
        ):
            continue
        words = re.findall(r"[A-Za-z]{2,}", text)
        if len(words) < 2 or not any(len(word) >= 4 for word in words):
            continue
        if any(word[0].islower() for word in words):
            return True
    return False


def english_sentence(value: str) -> bool:
    return english_prose(value)


def validate_translation(
    source: str,
    suggestion: str,
    language: str | None = None,
) -> list[str]:
    """Return human-readable problems with a staged translation."""
    problems: list[str] = []
    if not str(suggestion).strip():
        return ["empty translation"]
    for issue in template_problems(source, "en"):
        problems.append(f"source template: {issue}")
    for issue in message_problems(source, suggestion, language):
        problems.append(f"message template: {issue}")
    expected_placeholders = placeholders(source)
    actual_placeholders = placeholders(suggestion)
    if expected_placeholders != actual_placeholders:
        missing = sorted(expected_placeholders - actual_placeholders)
        extra = sorted(actual_placeholders - expected_placeholders)
        detail = []
        if missing:
            detail.append(f"missing {missing}")
        if extra:
            detail.append(f"unexpected {extra}")
        problems.append("placeholders differ (" + ", ".join(detail) + ")")
    expected_formulas = formula_tokens(source)
    actual_formulas = formula_tokens(suggestion)
    if expected_formulas != actual_formulas:
        problems.append(
            "math formulas differ "
            f"(expected {dict(expected_formulas)}, got {dict(actual_formulas)})"
        )
    if source != suggestion and source.strip() == suggestion.strip():
        problems.append("translation differs only by outer whitespace")
    return problems


def generated_key_map(root: pathlib.Path = ROOT) -> dict[str, str]:
    path = root / "app" / "lib" / "src" / "shared" / "i18n" / "i18n_keys.g.dart"
    if not path.is_file():
        return {}
    return {
        name: key
        for name, key in GENERATED_LINE.findall(
            path.read_text(encoding="utf-8")
        )
    }


def collect_usage(
    root: pathlib.Path,
    english_keys: Iterable[str],
) -> tuple[set[str], Counter]:
    """Collect key references from shipped Dart and the C++ engine.

    Mirrors the guard's L2 heuristic: static keys come from generated constants
    or quoted literals; engine failures and step notes are derived too.
    """
    keys = set(english_keys)
    generated = generated_key_map(root)
    counts: Counter = Counter()
    used: set[str] = set()

    lib_dir = root / "app" / "lib"
    generated_path = (
        root / "app" / "lib" / "src" / "shared" / "i18n" / "i18n_keys.g.dart"
    )
    if lib_dir.is_dir():
        for path in sorted(lib_dir.rglob("*.dart")):
            if path.resolve() == generated_path.resolve():
                continue
            text = path.read_text(encoding="utf-8")
            for name in re.findall(r"I18nKeys\.([A-Za-z0-9_]+)", text):
                key = generated.get(name)
                if key in keys:
                    used.add(key)
                    counts[key] += 1
            for key in DOTTED_KEY_CALL.findall(text) + DART_KEY.findall(text):
                if key in keys:
                    used.add(key)
                    counts[key] += 1

    core_dir = root / "core" / "src"
    if core_dir.is_dir():
        for path in sorted(core_dir.rglob("*.cpp")):
            text = path.read_text(encoding="utf-8")
            for key in ENGINE_KEY.findall(text):
                if key in keys:
                    used.add(key)
                    counts[key] += 1
            for code in FAILURE_CODE.findall(text):
                key = f"error.{code}"
                if key in keys:
                    used.add(key)
                    counts[key] += 1
            for title_name in STEP_TITLE_KEY.findall(text):
                key = f"step.note.{title_name}"
                if key in keys:
                    used.add(key)
                    counts[key] += 1

    # Same dynamic families and prefix filtering as the guard.
    used.update(
        key
        for key in keys
        if any(key.startswith(prefix) for prefix in DYNAMIC_KEY_PREFIXES)
    )
    used = {key for key in used if not key.endswith(("_", "."))}
    used = {key for key in used if not STUDY_PREFIX.fullmatch(key)}
    used = {
        f"error.{key}" if re.fullmatch(r"ode\.f\d+", key) else key
        for key in used
    }
    return {key for key in used if key in keys}, counts


def collect_test_keys(root: pathlib.Path, english_keys: Iterable[str]) -> set[str]:
    """Catalogue keys quoted by tests, mirroring the L2 fixture exclusion."""
    keys = set(english_keys)
    found: set[str] = set()
    test_dir = root / "app" / "test"
    if not test_dir.is_dir():
        return found
    for path in test_dir.rglob("*.dart"):
        text = path.read_text(encoding="utf-8")
        found.update(DOTTED_KEY_CALL.findall(text))
        found.update(DART_KEY.findall(text))
    return found & keys


def category_of(key: str) -> str:
    return key.split(".", 1)[0] if "." in key else "(root)"


def used_keys_sorted(counts: Counter) -> list[str]:
    return sorted(counts, key=lambda key: (-counts[key], key))

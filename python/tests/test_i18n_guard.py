"""Guard rails for the language-free core migration (L0-L3).

L0  no new Persian/Arabic text outside app/assets/i18n and the shrink-only allowlist
L1  every shipping translation file has the same keys as the English source,
    no empty values, and the same placeholders; the shipping list comes from
    app/assets/i18n/locales.json
L1b the English catalogue falls back to Persian for no sentence
L1c every shipping catalogue translates every English sentence (zero debt)
L1d no catalogue value is its own key
L1e the Persian catalogue translates every English sentence
L1f plural/select message templates parse and cover each locale's categories
L2  every dotted key used in Dart or C++ exists in the translation catalogues,
    static keys use generated I18nKeys constants, and codegen is in sync
L3  Python verification scripts contain no Persian/Arabic text

The source catalogue is ``en.json``; every shipping catalogue must be complete
and free of English sentences.
"""

from __future__ import annotations

import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
I18N_TOOLS = ROOT / "scripts" / "i18n"
if str(I18N_TOOLS) not in sys.path:
    sys.path.insert(0, str(I18N_TOOLS))

import common as i18n_common  # noqa: E402

ALLOWLIST = ROOT / "i18n_leak_allowlist.txt"
I18N_DIR = ROOT / "app" / "assets" / "i18n"
MANIFEST = I18N_DIR / "locales.json"
APP_LIB = ROOT / "app" / "lib"
GENERATED_KEYS = APP_LIB / "src" / "shared" / "i18n" / "i18n_keys.g.dart"

TEXT_SUFFIXES = {
    ".arb",
    ".c",
    ".cpp",
    ".dart",
    ".h",
    ".hpp",
    ".json",
    ".kt",
    ".kts",
    ".py",
    ".sh",
    ".txt",
    ".xml",
    ".yaml",
    ".yml",
}

SKIP_DIRS = {
    ".dart_tool",
    ".git",
    # A virtualenv is third-party source, not project text.
    ".venv",
    ".gradle",
    ".idea",
    ".cxx",
    "__pycache__",
    "build",
    "dist",
    "node_modules",
    # Downloaded third-party sources (llama.cpp) are not project text.
    "third_party",
    # Git-ignored local measurements and translation staging.
    "reports",
}

# Local multi-session archives are ignored by Git and are not project source.
SKIP_DIR_PREFIXES = ("infinit-sessions-backup-",)

# Test code quotes the localized strings it asserts on, and the screenshot
# harness picks labels in the language it is photographing; neither is shipped
# UI copy, so neither belongs in the leak scan.
SKIP_PREFIXES = (
    "app/test/",
    "app/tool/",
    "python/tests/",
)

# Persian/Arabic letters, Arabic presentation forms, and ZWNJ.  Persian digits
# (U+06F0-U+06F9) are inside the first range.
FORBIDDEN = re.compile(r"[\u0600-\u06FF\uFB50-\uFDFF\uFE70-\uFEFF\u200C]")
# Letters only: an English sentence may quote Persian digits (the numerals
# preference shows them), but never Persian prose.
FORBIDDEN_LETTERS = re.compile(
    r"[\u0621-\u064A\u066E-\u06D3\u06FA-\u06FF\uFB50-\uFDFF\uFE70-\uFEFF\u200C]"
)
PLACEHOLDER = re.compile(r"\{([A-Za-z_][A-Za-z0-9_]*)\}")
# A `$...$` or `$$...$$` span is typeset mathematics; its braces group LaTeX
# arguments (`\frac{dy}{dx}`) and are not translation placeholders.  Older
# catalogues also write supersubscripts bare (`e^{rx}`, `C_{1}`, `f^{(n+1)}`).
MATH_SPAN = re.compile(r"\$\$[\s\S]+?\$\$|\$[\s\S]+?\$")
SUPERSCRIPT = re.compile(r"[\^_]\{[^{}]*\}")
DOTTED_KEY_CALL = re.compile(
    r"(?<![A-Za-z0-9_])t\(\s*'([a-z][a-z0-9_]*(?:\.[a-z0-9_]+)+)'"
)

def _manifest_entries() -> list[dict]:
    """Return the validated locale entries from the shipping manifest."""
    if not MANIFEST.is_file():
        raise AssertionError(f"missing locale manifest: {_relative(MANIFEST)}")
    try:
        data = json.loads(MANIFEST.read_text(encoding="utf-8"))
    except json.JSONDecodeError as error:
        raise AssertionError(f"invalid {MANIFEST.name}: {error}") from error
    if not isinstance(data, dict):
        raise AssertionError("locales.json must contain a JSON object")
    default = data.get("default")
    if not isinstance(default, str) or not default:
        raise AssertionError("locales.json needs a default language")
    entries = data.get("locales")
    if not isinstance(entries, list) or not entries:
        raise AssertionError("locales.json needs a non-empty locales list")
    seen: set[str] = set()
    for entry in entries:
        if not isinstance(entry, dict):
            raise AssertionError("locales.json entries must be objects")
        code = entry.get("code")
        if not isinstance(code, str) or not code:
            raise AssertionError(f"locale entry needs a code: {entry!r}")
        if code in seen:
            raise AssertionError(f"duplicate locale code in manifest: {code}")
        seen.add(code)
        status = entry.get("status")
        if status not in ("shipping", "draft"):
            raise AssertionError(f"{code}: status must be shipping or draft")
        for field in ("english", "native"):
            if not isinstance(entry.get(field), str) or not entry[field]:
                raise AssertionError(f"{code}: {field} must be a non-empty string")
        if not isinstance(entry.get("rtl"), bool):
            raise AssertionError(f"{code}: rtl must be boolean")
        if not isinstance(entry.get("order"), int) or isinstance(entry.get("order"), bool):
            raise AssertionError(f"{code}: order must be an integer")
    if not any(entry["code"] == default and entry["status"] == "shipping" for entry in entries):
        raise AssertionError(f"default locale {default!r} must be a shipping entry")
    return entries


def _shipping_languages() -> tuple[str, ...]:
    entries = [
        entry
        for entry in _manifest_entries()
        if entry["status"] == "shipping"
    ]
    entries.sort(key=lambda entry: (entry["order"], entry["code"]))
    return tuple(entry["code"] for entry in entries)


def _placeholders(value: str) -> set[str]:
    return i18n_common.placeholders(value)


def _english_prose(value: str) -> bool:
    """True when a value carries a translatable English sentence."""
    return i18n_common.english_prose(value)


def _english_sentence(value: str) -> bool:
    return _english_prose(value)


def _relative(path: pathlib.Path) -> str:
    return path.relative_to(ROOT).as_posix()


def _is_allowed(relative: str) -> bool:
    # Documentation is not program logic, and translation data lives here.
    if relative.endswith(".md"):
        return True
    if relative.startswith("app/assets/i18n/"):
        return True
    return "_i18n_" in pathlib.PurePosixPath(relative).name


def _scan_text_files():
    for path in sorted(ROOT.rglob("*")):
        if not path.is_file() or path.suffix not in TEXT_SUFFIXES:
            continue
        relative = _relative(path)
        parts = pathlib.PurePosixPath(relative).parts
        if set(parts) & SKIP_DIRS:
            continue
        if any(part.startswith(SKIP_DIR_PREFIXES) for part in parts):
            continue
        if relative.startswith(SKIP_PREFIXES):
            continue
        if _is_allowed(relative):
            continue
        yield relative, path


def _offending_lines(path: pathlib.Path):
    text = path.read_text(encoding="utf-8", errors="replace")
    for number, line in enumerate(text.splitlines(), start=1):
        if FORBIDDEN.search(line):
            yield number, line


def _read_allowlist() -> dict[str, int]:
    allowed: dict[str, int] = {}
    if not ALLOWLIST.exists():
        return allowed
    for raw in ALLOWLIST.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        path, _, count = line.rpartition("\t")
        if not path:
            raise AssertionError(f"malformed allowlist entry: {raw!r}")
        allowed[path] = int(count)
    return allowed


def _catalogues() -> dict[str, dict[str, str]]:
    shipping = set(_shipping_languages())
    files = (
        sorted(
            path
            for path in I18N_DIR.glob("*.json")
            if path.name != MANIFEST.name and path.stem in shipping
        )
        if I18N_DIR.is_dir()
        else []
    )
    return {
        path.stem: json.loads(path.read_text(encoding="utf-8")) for path in files
    }


def language_leak_report() -> dict:
    """Collect the L0 scan without asserting, so harnesses can emit JSON.

    ``grown`` maps a path to ``(actual, allowed)``; ``stale`` maps a path to
    ``(allowed, actual)`` for every allowlist entry that no longer matches.
    A stale entry is either a file whose count shrank, or a file that is gone.
    """
    actual: dict[str, int] = {}
    samples: dict[str, list[str]] = {}
    for relative, path in _scan_text_files():
        lines = list(_offending_lines(path))
        if not lines:
            continue
        actual[relative] = len(lines)
        samples[relative] = [f"{relative}:{n}: {text.strip()}" for n, text in lines[:3]]

    allowed = _read_allowlist()

    grown = {
        path: (count, allowed.get(path, 0))
        for path, count in actual.items()
        if count > allowed.get(path, 0)
    }
    stale = {
        path: (cap, actual.get(path, 0))
        for path, cap in allowed.items()
        if actual.get(path, 0) != cap
    }
    return {
        "actual": actual,
        "samples": samples,
        "allowlist": allowed,
        "grown": grown,
        "stale": stale,
    }


def test_l0_no_new_language_leaks():
    report = language_leak_report()
    samples = report["samples"]

    problems: list[str] = []
    for path in sorted(report["grown"]):
        count, cap = report["grown"][path]
        problems.append(
            f"{path}: {count} language line(s), allowlist has {cap}\n  "
            + "\n  ".join(samples.get(path, []))
        )
    for path in sorted(report["stale"]):
        cap, count = report["stale"][path]
        problems.append(
            f"{path}: allowlist has {cap}, file has {count}"
            " (shrink the allowlist in the same commit)"
        )
    assert not problems, "i18n language leak:\n" + "\n".join(problems)


def test_l1_translation_keys_match():
    catalogues = _catalogues()
    if not catalogues:
        return  # Phase 2 creates the catalogue.

    shipping = _shipping_languages()
    for language in shipping:
        if language not in catalogues:
            raise AssertionError(f"missing catalogue {language}.json")
    if catalogues["en"] is None or not catalogues["en"]:
        raise AssertionError("en.json is the source catalogue and must not be empty")

    english = catalogues["en"]
    english_keys = set(english)
    problems: list[str] = []

    for language in shipping:
        catalogue = catalogues[language]
        missing = sorted(english_keys - set(catalogue))
        extra = sorted(set(catalogue) - english_keys)
        empty = sorted(
            key for key, value in catalogue.items() if not str(value).strip()
        )
        if missing:
            problems.append(f"{language}: missing keys {missing}")
        if empty:
            problems.append(f"{language}: empty values {empty}")
        if extra:
            problems.append(f"{language}: unexpected keys {extra}")

        for key in sorted(english_keys & set(catalogue)):
            if language != "en" and not str(catalogue[key]).strip():
                continue
            expected = _placeholders(english[key])
            actual = _placeholders(catalogue[key])
            if expected != actual:
                problems.append(
                    f"{language}:{key}: placeholders {sorted(actual)}"
                    f" != en {sorted(expected)}"
                )

    assert not problems, "translation key mismatch:\n" + "\n".join(problems)


def test_l1_manifest_matches_shipping_catalogues():
    """Manifest metadata is the UI source; catalogues may not drift from it."""
    entries = _manifest_entries()
    shipping = set(_shipping_languages())
    catalogues = _catalogues()
    problems: list[str] = []
    for entry in entries:
        code = entry["code"]
        if code not in shipping:
            continue
        catalogue = catalogues.get(code)
        if catalogue is None:
            problems.append(f"{code}: shipping catalogue {code}.json is missing")
            continue
        expected = {
            "__meta.english_name": entry["english"],
            "__meta.native_name": entry["native"],
            "__meta.rtl": "true" if entry["rtl"] else "false",
            "__meta.order": str(entry["order"]),
        }
        for key, value in expected.items():
            actual = catalogue.get(key)
            if actual != value:
                problems.append(
                    f"{code}: {key} is {actual!r}, manifest says {value!r}"
                )
    assert not problems, "locale manifest mismatch:\n" + "\n".join(problems)


def test_l1b_english_catalogue_is_persian_free():
    """X1 proof: the English catalogue must never fall back to Persian prose."""
    catalogues = _catalogues()
    if "en" not in catalogues:
        return
    offenders = sorted(
        key
        for key, value in catalogues["en"].items()
        if FORBIDDEN_LETTERS.search(str(value))
    )
    assert not offenders, (
        "Persian text found in en.json values: " + ", ".join(offenders)
    )


def english_sentence_report() -> dict | None:
    """Collect English sentences still carried by shipping catalogues."""
    catalogues = _catalogues()
    if "en" not in catalogues:
        return None
    english = catalogues["en"]
    rows: dict[str, dict] = {}
    problems: list[str] = []

    for language in _shipping_languages():
        if language == "en" or language not in catalogues:
            continue
        catalogue = catalogues[language]
        prose = sorted(
            key
            for key, value in catalogue.items()
            if key in english
            and key not in {"__meta.rtl"}
            and value == english[key]
            and _english_prose(value)
        )
        rows[language] = {
            "english_sentences": len(prose),
            "keys": prose,
        }
        if prose:
            problems.append(
                f"{language}: {len(prose)} English sentences remain: {prose[:5]}"
            )
    return {"rows": rows, "problems": problems}


def test_l1c_every_shipping_catalogue_is_free_of_english_sentences():
    """Zero debt: no shipping catalogue may leave an English sentence."""
    report = english_sentence_report()
    if report is None:
        return
    assert not report["problems"], "English prose in shipping catalogues:\n" + "\n".join(
        report["problems"]
    )


def test_l1c_no_retired_gap_documents():
    """The one-time gap list and English baseline are gone for good."""
    assert not (ROOT / "i18n_english_fallback_baseline.txt").exists()
    assert not (ROOT / "docs" / "i18n" / "gaps.md").exists()


def test_l1d_no_catalogue_value_is_its_own_key():
    """A raw key shown as a translation is a missing insertion, not a label."""
    catalogues = _catalogues()
    problems = [
        f"{language}:{key}"
        for language, catalogue in catalogues.items()
        for key, value in catalogue.items()
        if str(value) == key
    ]
    assert not problems, "translation equals its own key:\n" + "\n".join(
        problems
    )


def test_l1e_persian_translates_every_english_sentence():
    """Persian is complete: an English sentence must not stay untranslated.

    Single-word proper nouns and solver names (`LaTeX`, `Otsu`, `Sauvola`,
    `BiCGSTAB`, `GMRES`) are labels, not sentences, and are allowed.
    """
    catalogues = _catalogues()
    if "en" not in catalogues or "fa" not in catalogues:
        return
    english = catalogues["en"]
    persian = catalogues["fa"]
    persian_letters = re.compile(r"[\u0600-\u06FF]")
    offenders = [
        key
        for key, source in english.items()
        if not key.startswith("__meta.")
        and _english_sentence(source)
        and not persian_letters.search(str(persian.get(key, "")))
    ]
    assert not offenders, (
        "fa.json carries English sentences without Persian text: "
        + ", ".join(offenders)
    )


def test_l1f_message_templates_and_plurals_are_valid():
    """Plural/select expressions parse and provide every locale category."""
    catalogues = _catalogues()
    english = catalogues.get("en")
    if english is None:
        return
    problems: list[str] = []
    for language in _shipping_languages():
        catalogue = catalogues.get(language)
        if catalogue is None:
            continue
        for key in sorted(set(english) & set(catalogue)):
            for issue in i18n_common.message_problems(
                english[key], catalogue[key], language
            ):
                problems.append(f"{language}:{key}: {issue}")
    assert not problems, "message template problems:\n" + "\n".join(problems)


def test_l2_used_keys_exist_and_report_unused():
    catalogues = _catalogues()
    if "en" not in catalogues:
        return  # Phase 2 creates the catalogue.

    english_keys = set(catalogues["en"])
    used: set[str] = set()
    generated: dict[str, str] = {}
    if GENERATED_KEYS.is_file():
        for name, key in re.findall(
            r"static const String ([A-Za-z0-9_]+) = '([^']*)';",
            GENERATED_KEYS.read_text(encoding="utf-8"),
        ):
            generated[name] = key
    # Keys can be passed as arguments (`messageKey:`, nav helpers) as well as
    # through `t(...)`, so scan every quoted literal with a known namespace.
    dart_key = re.compile(
        r"'((?:nav|note|ui|topic|theorem|study|step|check|error|plot|ode|"
        r"assistant|scan|warning|assumption|cur|linalg)\.[a-z][a-z0-9_.]*)'"
    )
    for path in APP_LIB.rglob("*.dart"):
        if path == GENERATED_KEYS:
            continue
        text = path.read_text(encoding="utf-8")
        used.update(DOTTED_KEY_CALL.findall(text))
        used.update(dart_key.findall(text))
        for name in re.findall(r"I18nKeys\.([A-Za-z0-9_]+)", text):
            key = generated.get(name)
            if key is not None:
                used.add(key)
    # Fixture-only keys live in tests and are not part of the shipped catalogue.
    test_keys: set[str] = set()
    for path in (ROOT / "app" / "test").rglob("*.dart"):
        text = path.read_text(encoding="utf-8")
        test_keys.update(DOTTED_KEY_CALL.findall(text))
        test_keys.update(dart_key.findall(text))

    # The native engine is part of the code too: collect its literal keys and
    # its stable failure codes (the UI resolves `error.<code>`).
    engine_key = re.compile(
        r'"((?:ode|step|check|error|note|ui|plot|topic|warning|assumption|linalg)\.[a-z][a-z0-9_.]*)"'
    )
    # Every native translation unit carries the same obligation.
    failure_code = re.compile(
        r'(?:errorCode\s*=\s*|codedFailure\s*\(\s*'
        r'|failCode\s*\(\s*(?:r\s*,\s*)?|EngineError\s*\(\s*)"([a-z0-9_]+)"'
    )
    step_title_key = re.compile(r'"step\.title\.([a-z0-9_]+)"')
    for path in (ROOT / "core" / "src").rglob("*.cpp"):
        text = path.read_text(encoding="utf-8")
        used.update(engine_key.findall(text))
        for code in failure_code.findall(text):
            used.add(f"error.{code}")
        # `core_helpers.cpp::noteKeyFor` derives `step.note.<name>` from
        # `step.title.<name>` when a step omits an explicit note key.
        for title_name in step_title_key.findall(text):
            candidate = f"step.note.{title_name}"
            if candidate in english_keys:
                used.add(candidate)
    # Dynamic prefixes are keys by construction, not by a literal lookup.
    for prefix in (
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
    ):
        used.update(key for key in english_keys if key.startswith(prefix))

    # Fragments used to build dynamic keys are not keys themselves.
    used = {key for key in used if not key.endswith(("_", "."))}
    # `study.<id>.step.<n>` is a prefix; `.title`/`.detail` are the keys.
    # The same holds for `study.<id>.example.<n>` (`.problem`, `.answer`) and
    # `study.<id>.example.<n>.step.<k>`.
    study_prefix = re.compile(
        r"study\.[a-z_]+(?:\.example\.\d+(?:\.step\.\d+)?|\.step\.\d+)"
    )
    used = {key for key in used if not study_prefix.fullmatch(key)}
    # `ode.fN` literals are failure codes: the UI resolves `error.<code>`.
    used = {
        f"error.{key}" if re.fullmatch(r"ode\.f\d+", key) else key
        for key in used
    }
    missing_en = sorted(used - english_keys)
    assert not missing_en, f"keys used in code but missing from en.json: {missing_en}"
    if "fa" in catalogues:
        missing_fa = sorted(used - set(catalogues["fa"]))
        assert not missing_fa, f"keys used in code but missing from fa.json: {missing_fa}"

    # Error sentences are selected at runtime from engine codes, so a literal
    # scan cannot see them; do not report the whole `error.*` family as unused.
    unused = sorted(
        key
        for key in english_keys - used - test_keys
        if not key.startswith("error.")
    )
    if unused:
        print(
            f"warning: {len(unused)} unused translation keys, first 20: {unused[:20]}",
            file=sys.stderr,
        )


def test_l2_generated_keys_match_english():
    """The checked-in Dart constants cover every English key exactly once."""
    catalogues = _catalogues()
    if "en" not in catalogues:
        return
    english_keys = set(catalogues["en"])
    if not GENERATED_KEYS.is_file():
        raise AssertionError(
            f"missing generated key file: {_relative(GENERATED_KEYS)}; "
            "run python3 scripts/i18n/gen_keys.py"
        )
    pairs = re.findall(
        r"static const String ([A-Za-z0-9_]+) = '([^']*)';",
        GENERATED_KEYS.read_text(encoding="utf-8"),
    )
    names = [name for name, _ in pairs]
    values = [value for _, value in pairs]
    assert len(names) == len(set(names)), "duplicate generated constant names"
    assert len(values) == len(set(values)), "duplicate generated key values"
    missing = sorted(english_keys - set(values))
    extra = sorted(set(values) - english_keys)
    assert not missing, f"keys missing from {GENERATED_KEYS.name}: {missing[:20]}"
    assert not extra, f"stale keys in {GENERATED_KEYS.name}: {extra[:20]}"


def test_l2_static_key_literals_use_generated_constants():
    """Shipping Dart code must reference keys through I18nKeys constants."""
    catalogues = _catalogues()
    if "en" not in catalogues:
        return
    english_keys = set(catalogues["en"])
    literal = re.compile(r"'([a-z][a-z0-9_.]*)'")
    offenders: list[str] = []
    for path in sorted(APP_LIB.rglob("*.dart")):
        if path == GENERATED_KEYS:
            continue
        for number, line in enumerate(
            path.read_text(encoding="utf-8").splitlines(), start=1
        ):
            if line.lstrip().startswith("//"):
                continue
            for match in literal.finditer(line):
                if match.group(1) in english_keys:
                    offenders.append(
                        f"{_relative(path)}:{number}: {match.group(1)}"
                    )
    assert not offenders, (
        "raw catalogue key literals found; use I18nKeys instead:\n"
        + "\n".join(offenders[:20])
    )


def test_l3_python_scripts_are_language_free():
    offenders: list[str] = []
    for relative, path in _scan_text_files():
        if path.suffix != ".py":
            continue
        for number, line in _offending_lines(path):
            offenders.append(f"{relative}:{number}: {line.strip()}")
    assert not offenders, "Persian/Arabic text in Python scripts:\n" + "\n".join(
        offenders
    )

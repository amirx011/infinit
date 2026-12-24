"""Guard rails for the language-free core migration (L0-L3).

L0  no new Persian/Arabic text outside app/assets/i18n and the shrink-only allowlist
L1  every translation file has the same keys (or an explicit gap), no empty
    values, and the same placeholders as the English source; six catalogues
    ship: en, fa, de, es, fr and ru
L1b the English catalogue falls back to Persian for no sentence
L1c English prose in the other five catalogues is a measured, shrink-only
    baseline
L1d no catalogue value is its own key
L1e the Persian catalogue translates every English sentence
L2  every dotted key used in Dart or C++ exists in the translation catalogues
L3  Python verification scripts contain no Persian/Arabic text

The source catalogue is ``en.json``; ``fa.json`` must be complete.  The four
other catalogues may lag, but every missing key has to be on the complete list
in ``docs/i18n_gaps.md`` and the count of English sentences they still carry
has to match ``i18n_english_fallback_baseline.txt``.
"""

from __future__ import annotations

import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
ALLOWLIST = ROOT / "i18n_leak_allowlist.txt"
BASELINE = ROOT / "i18n_english_fallback_baseline.txt"
GAPS = ROOT / "docs" / "i18n_gaps.md"
I18N_DIR = ROOT / "app" / "assets" / "i18n"
APP_LIB = ROOT / "app" / "lib"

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
    # Downloaded third-party sources (llama.cpp, opencv) are not project text.
    "third_party",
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
ALL_LANGUAGES = (
    "en",
    "fa",
    "de",
    "es",
    "fr",
    "ru",
)


def _placeholders(value: str) -> set[str]:
    text = MATH_SPAN.sub("", str(value))
    text = SUPERSCRIPT.sub("", text)
    return set(PLACEHOLDER.findall(text))


def _english_prose(value: str) -> bool:
    """True when an English value carries a translatable sentence.

    Formulas, placeholder-only templates (`{var} → {point}`) and short labels
    (`f(x)`, `LaTeX`) are not prose and may stay identical across languages.
    """
    text = MATH_SPAN.sub("", str(value))
    text = PLACEHOLDER.sub(" ", text)
    return bool(re.search(r"[A-Za-z]{4,}", text))


def _english_sentence(value: str) -> bool:
    """True when a value is more than one word, unlike a label or a name."""
    text = MATH_SPAN.sub("", str(value))
    text = PLACEHOLDER.sub(" ", text)
    text = SUPERSCRIPT.sub("", text)
    words = re.findall(r"[A-Za-z]{2,}", text)
    return len(words) >= 2 and any(len(word) >= 4 for word in words)


def _relative(path: pathlib.Path) -> str:
    return path.relative_to(ROOT).as_posix()


def _is_allowed(relative: str) -> bool:
    # Documentation is not program logic, and translation data lives here.
    if relative.endswith(".md"):
        return True
    if relative.startswith("app/assets/i18n/"):
        return True
    # Store listings and their screenshot captions are written in the language
    # of the store they are for, so their Persian is the point, not a leak.
    if relative.startswith("docs/store/"):
        return True
    if relative == "scripts/common/store_captions.json":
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
    files = sorted(I18N_DIR.glob("*.json")) if I18N_DIR.is_dir() else []
    return {
        path.stem: json.loads(path.read_text(encoding="utf-8")) for path in files
    }


def _documented_gaps(english: set[str]) -> set[str]:
    if not GAPS.is_file():
        return set()
    text = GAPS.read_text(encoding="utf-8")
    # Only the machine-readable list at the end is authoritative; the prose
    # above it may mention keys that are already translated.
    section = (
        text[text.index("## Complete list") :]
        if "## Complete list" in text
        else text
    )
    return {
        key
        for key in re.findall(r"`([a-z][a-z0-9_.]+)`", section)
        if key in english
    }


def _read_baseline() -> dict[str, int]:
    baseline: dict[str, int] = {}
    if not BASELINE.exists():
        return baseline
    for raw in BASELINE.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        language, _, count = line.rpartition("\t")
        baseline[language] = int(count)
    return baseline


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

    for language in ALL_LANGUAGES:
        if language not in catalogues:
            raise AssertionError(f"missing catalogue {language}.json")
    if catalogues["en"] is None or not catalogues["en"]:
        raise AssertionError("en.json is the source catalogue and must not be empty")

    english = catalogues["en"]
    english_keys = set(english)
    documented = _documented_gaps(english_keys)
    problems: list[str] = []

    for language in ALL_LANGUAGES:
        catalogue = catalogues[language]
        missing = sorted(english_keys - set(catalogue))
        extra = sorted(set(catalogue) - english_keys)
        empty = sorted(
            key for key, value in catalogue.items() if not str(value).strip()
        )
        if empty:
            problems.append(f"{language}: empty values {empty}")
        if extra:
            problems.append(f"{language}: unexpected keys {extra}")

        if language == "fa":
            if missing:
                problems.append(f"fa: missing keys {missing}")
            gaps = []
        else:
            # The four fallback catalogues may only lag by the documented list.
            gaps = [key for key in missing if key not in documented]
            if gaps:
                problems.append(f"{language}: undocumented missing keys {gaps}")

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

    # A key listed as missing must still be missing; a translation closes the gap.
    for language in ALL_LANGUAGES:
        if language in ("en", "fa"):
            continue
        present = set(catalogues[language])
        closed = sorted(key for key in documented if key in present)
        if closed:
            problems.append(
                f"{language}: {len(closed)} documented gaps are now translated, "
                f"remove them from docs/i18n_gaps.md: {closed[:10]}"
            )

    assert not problems, "translation key mismatch:\n" + "\n".join(problems)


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


def english_fallback_report() -> dict | None:
    """Count English prose carried by fallback catalogues without asserting."""
    catalogues = _catalogues()
    if "en" not in catalogues:
        return None
    english = catalogues["en"]
    baseline = _read_baseline()
    rows: dict[str, dict] = {}
    problems: list[str] = []

    for language in ALL_LANGUAGES:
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
        actual = len(prose)
        expected = baseline.get(language)
        rows[language] = {
            "actual": actual,
            "baseline": expected,
            "delta": None if expected is None else actual - expected,
            "keys": prose,
        }
        if expected is None:
            problems.append(
                f"{language}: no baseline entry (measured {actual}); add it to "
                f"{BASELINE.name} with a comment"
            )
        elif actual > expected:
            problems.append(
                f"{language}: {actual} English sentences, baseline {expected}; "
                f"translate or record the new strings: {prose[:5]}"
            )
        elif actual < expected:
            problems.append(
                f"{language}: {actual} English sentences, baseline {expected}; "
                f"lower the baseline in the same commit"
            )
    return {"rows": rows, "problems": problems}


def test_l1c_english_prose_in_fallback_catalogues_is_shrink_only():
    """Count the sentences the other five catalogues still carry in English.

    Translating them is a translator's job, not a test's, but the count may not
    grow: a new English string in a translated catalogue is a regression.
    """
    report = english_fallback_report()
    if report is None:
        return
    assert not report["problems"], "English prose in fallback catalogues:\n" + "\n".join(
        report["problems"]
    )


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


def test_l2_used_keys_exist_and_report_unused():
    catalogues = _catalogues()
    if "en" not in catalogues:
        return  # Phase 2 creates the catalogue.

    english_keys = set(catalogues["en"])
    used: set[str] = set()
    # Keys can be passed as arguments (`messageKey:`, nav helpers) as well as
    # through `t(...)`, so scan every quoted literal with a known namespace.
    dart_key = re.compile(
        r"'((?:nav|note|ui|topic|theorem|study|step|check|error|plot|ode|"
        r"assistant|scan|warning|assumption|cur|linalg)\.[a-z][a-z0-9_.]*)'"
    )
    for path in APP_LIB.rglob("*.dart"):
        text = path.read_text(encoding="utf-8")
        used.update(DOTTED_KEY_CALL.findall(text))
        used.update(dart_key.findall(text))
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

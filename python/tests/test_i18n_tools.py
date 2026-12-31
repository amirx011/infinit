"""Tests for the Phase 2 i18n report/fill developer tools."""

from __future__ import annotations

import importlib.util
import json
import pathlib
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
I18N_TOOLS = ROOT / "scripts" / "i18n"
if str(I18N_TOOLS) not in sys.path:
    sys.path.insert(0, str(I18N_TOOLS))

import common  # noqa: E402
import fill  # noqa: E402
import report  # noqa: E402
import review  # noqa: E402

_LOCALE_SPEC = importlib.util.spec_from_file_location(
    "i18n_locale_tool", I18N_TOOLS / "locale_tool.py"
)
assert _LOCALE_SPEC and _LOCALE_SPEC.loader
locale_tool = importlib.util.module_from_spec(_LOCALE_SPEC)
_LOCALE_SPEC.loader.exec_module(locale_tool)


def _write(path: pathlib.Path, data: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(data, str):
        path.write_text(data, encoding="utf-8")
    else:
        path.write_text(
            json.dumps(data, indent=2, ensure_ascii=False) + "\n",
            encoding="utf-8",
        )


def _fixture(root: pathlib.Path) -> None:
    _write(
        root / "app/assets/i18n/locales.json",
        {
            "default": "en",
            "locales": [
                {
                    "code": "en",
                    "english": "English",
                    "native": "English",
                    "rtl": False,
                    "order": 0,
                    "status": "shipping",
                },
                {
                    "code": "de",
                    "english": "German",
                    "native": "Deutsch",
                    "rtl": False,
                    "order": 1,
                    "status": "shipping",
                },
                {
                    "code": "xx",
                    "english": "Draft",
                    "native": "Draft",
                    "rtl": False,
                    "order": 2,
                    "status": "draft",
                },
            ],
        },
    )
    _write(
        root / "app/assets/i18n/en.json",
        {
            "__meta.english_name": "English",
            "__meta.native_name": "English",
            "__meta.rtl": "false",
            "ui.alpha": "Alpha value {name}",
            "ui.beta": "Solve $x^{2}$ for {value}",
            "ui.gamma": "Only English",
            "ui.formula": "Formula $x^2$ for {value}",
            "ui.unused": "Unused key",
        },
    )
    _write(
        root / "app/assets/i18n/de.json",
        {
            "__meta.english_name": "German",
            "__meta.native_name": "Deutsch",
            "__meta.rtl": "false",
            "ui.alpha": "Alpha value {name}",
            "ui.beta": "Löse $x^{2}$ für {wert}",
            "ui.unused": "Unbenutzt",
            "ui.old": "Alt",
        },
    )
    _write(
        root / "app/assets/i18n/xx.json",
        {
            "ui.alpha": "",
        },
    )
    _write(
        root / "app/lib/main.dart",
        "void f(dynamic l) {\n"
        "  l.t('ui.alpha');\n"
        "  l.t('ui.beta');\n"
        "  l.t('ui.gamma');\n"
        "  l.t('ui.formula');\n"
        "}\n",
    )


def test_report_flags_debt_and_hides_drafts_from_gate(tmp_path: pathlib.Path) -> None:
    _fixture(tmp_path)
    data = report.build_report(tmp_path)

    assert data["shipping"] == ["en", "de"]
    assert data["drafts"] == ["xx"]
    de = data["locales"]["de"]
    assert de["missing"] == ["ui.formula", "ui.gamma"] or set(de["missing"]) == {
        "ui.formula",
        "ui.gamma",
    }
    assert de["extra"] == ["ui.old"]
    assert de["untranslated_english"] == ["ui.alpha"]
    mismatches = {item["key"] for item in de["placeholder_mismatches"]}
    assert mismatches == {"ui.beta"}
    # Draft locale debt is reported but never enters the shipping gate.
    assert data["locales"]["xx"]["status"] == "draft"
    assert all(not problem.startswith("xx") for problem in data["gate"]["problems"])
    assert data["unused_keys"] == ["ui.unused"]
    assert "ui.alpha" in {item["key"] for item in data["top_used_keys"]}
    # English itself is not counted as untranslated debt.
    assert data["locales"]["en"]["untranslated_english"] == []


def test_report_check_fails_on_debt_and_writes_output(tmp_path: pathlib.Path) -> None:
    _fixture(tmp_path)
    out = tmp_path / "reports/i18n.json"
    result = report.main(
        ["--out", str(out), "--check", "--quiet"], root=tmp_path
    )
    assert result == 1
    assert out.is_file()
    data = json.loads(out.read_text(encoding="utf-8"))
    assert data["gate"]["clean"] is False


def test_fill_stages_pending_worklist_without_touching_shipping(
    tmp_path: pathlib.Path,
) -> None:
    _fixture(tmp_path)
    before = (tmp_path / "app/assets/i18n/de.json").read_bytes()
    result = fill.main([], root=tmp_path)
    assert result == 0

    stage = tmp_path / "reports/i18n/suggested/de.suggested.json"
    assert stage.is_file()
    assert not (tmp_path / "reports/i18n/suggested/xx.suggested.json").exists()
    data = json.loads(stage.read_text(encoding="utf-8"))
    assert data["__staging"]["language"] == "de"
    assert data["translations"] == {}
    assert set(data["pending"]) == {"ui.alpha", "ui.formula", "ui.gamma"}
    assert (tmp_path / "app/assets/i18n/de.json").read_bytes() == before


def test_fill_validates_placeholders_and_formulas(tmp_path: pathlib.Path) -> None:
    _fixture(tmp_path)
    input_file = tmp_path / "input.json"
    _write(
        input_file,
        {
            "ui.alpha": "Alpha {name} gelöst",
            "ui.formula": "Formel $x^2$ für {value}",
            "ui.gamma": "Nur Deutsch",
        },
    )
    assert (
        fill.main(
            ["--language", "de", "--input", str(input_file)], root=tmp_path
        )
        == 0
    )
    stage = tmp_path / "reports/i18n/suggested/de.suggested.json"
    data = json.loads(stage.read_text(encoding="utf-8"))
    assert data["pending"] == []
    assert data["translations"]["ui.gamma"] == "Nur Deutsch"

    bad = tmp_path / "bad.json"
    _write(bad, {"ui.formula": "Formel $x^2$ für {wert}"})
    with pytest.raises(SystemExit):
        fill.main(["--language", "de", "--input", str(bad)], root=tmp_path)

    bad_formula = tmp_path / "bad_formula.json"
    _write(bad_formula, {"ui.formula": "Formel x^2 für {wert}"})
    with pytest.raises(SystemExit):
        fill.main(
            ["--language", "de", "--input", str(bad_formula)], root=tmp_path
        )


def test_fill_rejects_staging_under_assets_and_accepts_draft_selection(
    tmp_path: pathlib.Path,
) -> None:
    _fixture(tmp_path)
    with pytest.raises(SystemExit):
        fill.main(
            ["--language", "de", "--out-dir", "app/assets/i18n"], root=tmp_path
        )
    assert fill.main(["--language", "xx"], root=tmp_path) == 0
    draft_file = tmp_path / "reports/i18n/suggested/xx.suggested.json"
    assert draft_file.is_file()
    data = json.loads(draft_file.read_text(encoding="utf-8"))
    assert data["__staging"]["language"] == "xx"


def test_validation_keeps_staged_translation_rules_consistent() -> None:
    assert common.validate_translation("Hello {name}", "Hallo {name}") == []
    assert common.validate_translation("Formula $x^2$", "Formel x^2")
    assert common.validate_translation("Hello {name}", "Hallo {nom}")
    assert common.validate_translation("Hello {name}", "   ")


def test_english_prose_ignores_labels_names_and_identifier_lists() -> None:
    assert common.english_prose("Open the settings panel")
    assert common.english_prose("Open file")
    assert not common.english_prose("LaTeX")
    assert not common.english_prose("Runge-Kutta (RK4)")
    assert not common.english_prose("Tokyo Night")
    assert not common.english_prose("Matrix $A$")
    assert not common.english_prose("exp(A) exp(-A) = I")
    assert not common.english_prose("0, pi/2, inf")
    assert not common.english_prose("prism, pyramid, spherical_cap, torus")


def test_template_parser_checks_plural_and_select_syntax() -> None:
    english = "{n, plural, one {{n} item} other {{n} items}}"
    assert common.template_problems(english, "en") == []
    assert common.placeholders(english) == {"n"}
    assert common.inspect_template(english).plural_selectors == {
        "n": {"one", "other"}
    }
    assert common.template_problems("{n, plural, one {{n} item}}", "en")
    assert common.template_problems(english, "ru")
    russian = (
        "{n, plural, one {{n} товар} few {{n} товара} "
        "many {{n} товаров} other {{n} товара}}"
    )
    assert common.template_problems(russian, "ru") == []
    assert common.placeholders(russian) == {"n"}

    select = "{kind, select, alpha {{n} first} other {{n} rest}}"
    assert common.template_problems(select, "en") == []
    assert common.placeholders(select) == {"kind", "n"}
    assert common.template_problems("{kind, select, alpha {first}}", "en")
    assert common.template_problems(
        "{kind, select, alpha {first} other {rest}}".replace("other", "banana"),
        "en",
    )


def test_validate_translation_enforces_plural_structure_and_categories() -> None:
    source = "{n, plural, one {{n} item} other {{n} items}}"
    assert (
        common.validate_translation(
            source,
            "{n, plural, one {{n} Element} other {{n} Elemente}}",
            "de",
        )
        == []
    )
    collapsed = common.validate_translation(source, "{n} Elemente", "de")
    assert any("plural expression for 'n' is missing" in item for item in collapsed)

    missing_categories = common.validate_translation(
        source,
        "{n, plural, one {{n} товар} other {{n} товаров}}",
        "ru",
    )
    assert any(
        "missing categories" in item and "few" in item
        for item in missing_categories
    )

    bad_placeholder = common.validate_translation(
        source,
        "{n, plural, one {{n} Element} other {{m} Elemente}}",
        "de",
    )
    assert any("placeholders differ" in item for item in bad_placeholder)


def test_english_prose_ignores_plural_scaffolding_and_invariant_forms() -> None:
    assert not common.english_prose(
        "{n, plural, one {{n} point} other {{n} points}}"
    )
    assert common.english_prose(
        "{n, plural, one {{n} root was found.} other {{n} roots were found.}}"
    )


def test_report_gate_flags_message_template_problems(tmp_path: pathlib.Path) -> None:
    _write(
        tmp_path / "app/assets/i18n/locales.json",
        {
            "default": "en",
            "locales": [
                {
                    "code": "en",
                    "english": "English",
                    "native": "English",
                    "rtl": False,
                    "order": 0,
                    "status": "shipping",
                },
                {
                    "code": "de",
                    "english": "German",
                    "native": "Deutsch",
                    "rtl": False,
                    "order": 1,
                    "status": "shipping",
                },
            ],
        },
    )
    _write(
        tmp_path / "app/assets/i18n/en.json",
        {
            "ui.plural":
                "{n, plural, one {{n} item} other {{n} items}}",
        },
    )
    _write(
        tmp_path / "app/assets/i18n/de.json",
        {"ui.plural": "{n} Artikel"},
    )
    data = report.build_report(tmp_path)
    assert data["locales"]["de"]["template_mismatch_count"] == 1
    problems = data["locales"]["de"]["template_mismatches"][0]["problems"]
    assert any("plural expression" in item for item in problems)
    assert any("message template problems" in item for item in data["gate"]["problems"])


def test_report_gate_flags_formula_mismatches(tmp_path: pathlib.Path) -> None:
    _write(
        tmp_path / "app/assets/i18n/locales.json",
        {
            "default": "en",
            "locales": [
                {
                    "code": "en",
                    "english": "English",
                    "native": "English",
                    "rtl": False,
                    "order": 0,
                    "status": "shipping",
                },
                {
                    "code": "de",
                    "english": "German",
                    "native": "Deutsch",
                    "rtl": False,
                    "order": 1,
                    "status": "shipping",
                },
            ],
        },
    )
    _write(
        tmp_path / "app/assets/i18n/en.json",
        {"ui.formula": "Value $x^{2}$ here"},
    )
    _write(
        tmp_path / "app/assets/i18n/de.json",
        {"ui.formula": "Wert x² hier"},
    )
    data = report.build_report(tmp_path)
    assert data["locales"]["de"]["formula_mismatch_count"] == 1
    assert any(
        "formula mismatches" in item for item in data["gate"]["problems"]
    )


def test_review_writes_html_tsv_and_json_with_checks(
    tmp_path: pathlib.Path,
) -> None:
    _fixture(tmp_path)
    result = review.main(
        [
            "--locales",
            "de",
            "--keys",
            "ui.alpha,ui.beta,ui.formula",
            "--title",
            "sample review",
            "--quiet",
        ],
        root=tmp_path,
    )
    assert result == 0
    out = tmp_path / "reports/i18n/review"
    assert (out / "review.html").is_file()
    assert (out / "review.tsv").is_file()
    data = json.loads((out / "review.json").read_text(encoding="utf-8"))
    assert data["title"] == "sample review"
    assert data["summary"] == {"rows": 3, "flagged": 3, "ok": 0}
    by_key = {row["key"]: row for row in data["rows"]}
    assert "untranslated English" in by_key["ui.alpha"]["checks"]
    assert "placeholder mismatch" in by_key["ui.beta"]["checks"]
    assert "missing" in by_key["ui.formula"]["checks"]
    tsv = (out / "review.tsv").read_text(encoding="utf-8")
    assert "ui.beta" in tsv and "Alpha value {name}" in tsv
    html = (out / "review.html").read_text(encoding="utf-8")
    assert "sample review" in html and "review-data" in html
    assert "Export decisions JSON" in html


def test_review_accepts_backtranslations_and_rejects_bad_keys(
    tmp_path: pathlib.Path,
) -> None:
    _fixture(tmp_path)
    back = tmp_path / "back.json"
    _write(back, {"de": {"ui.alpha": "آلفا {name}"}})
    result = review.main(
        [
            "--locales",
            "de",
            "--keys",
            "ui.alpha",
            "--backtranslations",
            str(back),
            "--quiet",
        ],
        root=tmp_path,
    )
    assert result == 0
    data = json.loads(
        (tmp_path / "reports/i18n/review/review.json").read_text(
            encoding="utf-8"
        )
    )
    assert data["rows"][0]["back_translation"] == "آلفا {name}"

    with pytest.raises(SystemExit):
        review.main(
            ["--locales", "de", "--keys", "ui.nope", "--quiet"],
            root=tmp_path,
        )
    with pytest.raises(SystemExit):
        review.main(["--locales", "zz", "--keys", "ui.alpha", "--quiet"], root=tmp_path)


def test_locale_add_creates_draft_skeleton(tmp_path: pathlib.Path) -> None:
    _fixture(tmp_path)
    assert (
        locale_tool.main(
            ["add", "ja", "--english", "Japanese", "--native", "日本語"],
            root=tmp_path,
        )
        == 0
    )
    manifest = json.loads(
        (tmp_path / "app/assets/i18n/locales.json").read_text(encoding="utf-8")
    )
    entry = next(item for item in manifest["locales"] if item["code"] == "ja")
    assert entry["status"] == "draft"
    assert entry["english"] == "Japanese"
    assert entry["native"] == "日本語"
    assert entry["rtl"] is False
    assert entry["order"] == 3
    skeleton = json.loads(
        (tmp_path / "app/assets/i18n/ja.json").read_text(encoding="utf-8")
    )
    assert skeleton["__meta.english_name"] == "Japanese"
    assert skeleton["__meta.native_name"] == "日本語"
    assert skeleton["__meta.order"] == "3"
    assert skeleton["__meta.rtl"] == "false"
    assert skeleton["ui.alpha"] == ""
    assert skeleton["ui.beta"] == ""
    data = report.build_report(tmp_path)
    assert "ja" in data["drafts"]
    assert all(not problem.startswith("ja") for problem in data["gate"]["problems"])
    with pytest.raises(SystemExit):
        locale_tool.main(["add", "ja"], root=tmp_path)
    with pytest.raises(SystemExit):
        locale_tool.main(["add", "Bad Code"], root=tmp_path)

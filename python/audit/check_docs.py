"""Run the examples printed in README.md and docs/*.md against the real core.

Phase 5 of ANOMALY_AUDIT_PLAN.md.  Three kinds of claim are executable:

1. every ```json request block in the documentation (``docs/api.md``);
2. every ODE listed under "Sample inputs" in ``docs/expressions.md``;
3. the method/classification claims in ``docs/ode_method_selection.md`` and
   ``docs/classification_order.md``, encoded as (input, type, method,
   closed_form).

The script also refuses README text that still describes the removed neural
recognizer or its ONNX model package, because the classical scanner is the only
reader in the build.

Run:  python3 python/audit/check_docs.py
"""

from __future__ import annotations

import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "python" / "bughunt"))
sys.path.insert(0, str(ROOT / "python" / "audit"))

from contract import validate_response  # noqa: E402
from harness import Engine  # noqa: E402

DOCS = [ROOT / "README.md", *sorted((ROOT / "docs").rglob("*.md"))]
# Historical design plans and store copy are not the current contract.
SKIP = ("store", "scanner")

# Claims from docs/ode_method_selection.md and docs/classification_order.md.
METHOD_CLAIMS = [
    ("y'' + 3y' + 2y = 0", "linear_cc", "characteristic_equation", True),
    ("y'' - 3y' + 2y = exp(x)", "linear_cc", "undetermined_coefficients", True),
    ("y'' + y = tan(x)", "linear_cc", "variation_of_parameters", True),
    ("y'' - y = 1/x", "linear_cc", "variation_of_parameters", False),
    ("x^2*y'' + x*y' + y = 0", "linear_higher", "cauchy_euler", True),
    ("y'' = 6x", "direct_integration", "direct_integration", True),
    ("y' = y", "separable", "separable", True),
    ("y' + y/x = x^2", "linear", "integrating_factor", True),
    ("(2y - 3x)dx + x dy = 0", "linear", "integrating_factor", True),
    ("y = x*y' + (y')^2", "clairaut", "clairaut", True),
    ("(y')^3 - y*y' = 0", "lagrange", "", True),
]

# The README "Limitations" section, one probe per sentence.
LIMITATION_CLAIMS = [
    # Open integral stays exact and open.
    ("y'' + y = 1/x", "open", "Integral("),
    # Unsupported first order names the failure.
    ("y' = sin(x*y)", "ode.f16", ""),
    # Unsupported higher order names the failure.
    ("y''' = x*sin(y)", "ode.f14", ""),
    # Non-linear second order gets the labelled numeric path.
    ("y'' = y' + y^2", "numeric", "y^2 + y'"),
    # A function outside the parser is rejected, not misread.
    ("y'' + y = gamma(x)", "unknown_function", ""),
]

# Statements the README makes about the scanner and privacy.
README_MUST_SAY = (
    "on the device",
    "classical scanner",
    "Nothing is uploaded",
)
README_MUST_NOT_SAY = (
    "ONNX Runtime",
    "neural model",
    "pix2text",
    "libmathrecog",
    "236-template",
)

# The recognizer is opt-in, and its build instructions name the runtime honestly.
# A forbidden phrase is allowed only inside the section that turns it on; every
# claim elsewhere still has to describe the classical release.
OPT_IN_MARKER = "INFINIT_RECOGNIZER=1"


def _doc_files():
    for path in DOCS:
        if any(part in SKIP for part in path.parts):
            continue
        yield path


def _json_requests(engine: Engine, problems: list[str]) -> int:
    count = 0
    for path in _doc_files():
        text = path.read_text(encoding="utf-8")
        for match in re.finditer(r"```json\s*\n(.*?)```", text, re.S):
            block = match.group(1).strip()
            try:
                payload = json.loads(block)
            except json.JSONDecodeError as error:
                # Ellipses and prose abbreviations are illustrative, not a
                # request.  A block that claims to be a request must parse.
                if "..." in block or "\u2026" in block:
                    continue
                problems.append(f"{path.name}: invalid JSON block: {error}")
                continue
            # A response example also carries "mode"; only a block that names
            # the actual input is a request.
            if not isinstance(payload, dict) or "mode" not in payload:
                continue
            if "input" not in payload and "functions" not in payload:
                continue
            count += 1
            payload.setdefault("lang", "en")
            response = engine.call(payload)
            problems.extend(
                validate_response(response, f"{path.name} {payload['mode']}")
            )
            if not response.get("ok") and response.get("error_code") in {
                "bad_request",
                "unknown_mode",
            }:
                problems.append(
                    f"{path.name} {payload['mode']}: documented request is "
                    f"rejected: {response.get('error_code')}"
                )
    return count


def _sample_equations(engine: Engine, problems: list[str]) -> int:
    path = ROOT / "docs" / "expressions.md"
    text = path.read_text(encoding="utf-8")
    # The marker keeps this script free of non-English prose (the i18n guard
    # scans python/ for it) while the section title stays Persian.
    marker = "<!-- doc-test: samples -->"
    if marker not in text:
        problems.append("docs/expressions.md: sample-input marker is missing")
        return 0
    section = text.split(marker, 1)[1]
    block = re.search(r"```\s*\n(.*?)```", section, re.S)
    if not block:
        problems.append("docs/expressions.md: sample-input block is missing")
        return 0
    count = 0
    for line in block.group(1).splitlines():
        equation = line.strip()
        if not equation:
            continue
        count += 1
        response = engine.call({"mode": "ode", "input": equation, "lang": "en"})
        problems.extend(validate_response(response, f"expression {equation}"))
        if not response.get("ok"):
            problems.append(
                f"docs/expressions.md sample {equation!r} failed: "
                f"{response.get('error_code')}"
            )
    return count


def _method_claims(engine: Engine, problems: list[str]) -> int:
    for input_text, type_id, method, closed in METHOD_CLAIMS:
        response = engine.call({"mode": "ode", "input": input_text, "lang": "en"})
        problems.extend(validate_response(response, f"method {input_text}"))
        if not response.get("ok"):
            problems.append(f"{input_text!r} did not solve")
            continue
        if response.get("type_id") != type_id:
            problems.append(
                f"{input_text!r}: type {response.get('type_id')!r}, "
                f"documented {type_id!r}"
            )
        if response.get("method") != method:
            problems.append(
                f"{input_text!r}: method {response.get('method')!r}, "
                f"documented {method!r}"
            )
        if response.get("closed_form") is not closed:
            problems.append(
                f"{input_text!r}: closed_form={response.get('closed_form')}, "
                f"documented {closed}"
            )
        if method == "variation_of_parameters" and not closed:
            if "Integral(" not in str((response.get("solution") or {}).get("plain")):
                problems.append(f"{input_text!r}: open answer lost its Integral node")
    return len(METHOD_CLAIMS)


# English phrases only: python/ is scanned for non-English prose by the i18n
# guard, and the English README/docs are where the old scanner claim lived.
STALE = (
    "libmathrecog",
    "pix2text-mfr",
    "recog_recognize",
)


def _stale_phrases(problems: list[str]) -> int:
    """The neural recognizer is gone; no current doc may still describe it."""
    count = 0
    for path in _doc_files():
        text = path.read_text(encoding="utf-8")
        for phrase in STALE:
            count += 1
            if phrase.lower() in text.lower():
                problems.append(f"{path.name}: stale phrase {phrase!r}")
    return count


def _limitation_claims(engine: Engine, problems: list[str]) -> int:
    for input_text, expected, extra in LIMITATION_CLAIMS:
        response = engine.call({"mode": "ode", "input": input_text, "lang": "en"})
        problems.extend(validate_response(response, f"limitation {input_text}"))
        if expected == "open":
            if response.get("closed_form") is not False:
                problems.append(f"{input_text!r}: limitation says closed_form=false")
            if extra not in str((response.get("solution") or {}).get("plain")):
                problems.append(f"{input_text!r}: limitation says it keeps {extra}")
        elif expected == "numeric":
            if not response.get("numeric_only") or response.get("method") != "runge_kutta":
                problems.append(f"{input_text!r}: limitation says a labelled RK4 answer")
            if response.get("numeric_rhs") != extra:
                problems.append(f"{input_text!r}: numeric RHS is {response.get('numeric_rhs')!r}")
        else:
            if response.get("ok") is not False or response.get("error_code") != expected:
                problems.append(
                    f"{input_text!r}: expected failure {expected}, got "
                    f"{response.get('error_code')!r}"
                )
    return len(LIMITATION_CLAIMS)


def _readme_sections(text: str) -> list[str]:
    sections: list[list[str]] = [[]]
    for line in text.splitlines(keepends=True):
        if line.startswith("## ") and sections[-1]:
            sections.append([])
        sections[-1].append(line)
    return ["".join(lines) for lines in sections]


def _readme_claims(problems: list[str]) -> int:
    text = (ROOT / "README.md").read_text(encoding="utf-8")
    for phrase in README_MUST_SAY:
        if phrase.lower() not in text.lower():
            problems.append(f"README.md: must mention {phrase!r}")
    # Each phrase is checked per section, so the opt-in build notes can name the
    # runtime they fetch without letting a shipped-feature claim into the README.
    for section in _readme_sections(text):
        if OPT_IN_MARKER in section:
            continue
        for phrase in README_MUST_NOT_SAY:
            if phrase.lower() in section.lower():
                problems.append(f"README.md: still says {phrase!r}")
    return len(README_MUST_SAY) + len(README_MUST_NOT_SAY)


def main() -> int:
    engine = Engine()
    problems: list[str] = []
    json_count = _json_requests(engine, problems)
    sample_count = _sample_equations(engine, problems)
    method_count = _method_claims(engine, problems)
    readme_count = _readme_claims(problems)
    limitation_count = _limitation_claims(engine, problems)
    stale_count = _stale_phrases(problems)

    report = {
        "json_requests": json_count,
        "sample_equations": sample_count,
        "method_claims": method_count,
        "readme_claims": readme_count,
        "limitation_claims": limitation_count,
        "stale_phrases": stale_count,
        "problems": problems,
    }
    (ROOT / "reports" / "doc_tests.json").write_text(
        json.dumps(report, ensure_ascii=False, indent=1) + "\n", encoding="utf-8"
    )
    for problem in problems:
        print(problem)
    print(
        f"docs: {json_count} JSON requests, {sample_count} sample equations, "
        f"{method_count} method claims, {readme_count} README claims, "
        f"{limitation_count} limitation claims, {stale_count} stale-phrase checks; "
        f"{len(problems)} problem(s)"
    )
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())

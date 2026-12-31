"""JSON response contract for the native engine.

`docs/engine/api.md` is the prose contract; this module is the executable one.  It is
shared by `python/audit/check_contract.py` (every corpus response) and
`python/audit/check_docs.py` (every request printed in the documentation).

The contract is intentionally narrower than the full response: it names the
fields every client may rely on and the invariants between them.  Extra fields
are allowed, which is what `docs/engine/api.md` section 6 promises.
"""

from __future__ import annotations

import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
I18N_DIR = ROOT / "app" / "assets" / "i18n"

# Types are checked by name so a list of allowed Python types stays readable.
REQUIRED = {
    "ok": (bool,),
    "mode": (str,),
    "type_id": (str,),
    "error": (str,),
    "error_code": (str,),
    "engine": (str,),
    "time_ms": (int,),
    "closed_form": (bool,),
    "steps": (list,),
    "checks": (list,),
    "warnings": (list,),
    "assumptions": (list,),
}

# A topic answer is a table rather than a single expression; these fields are
# optional there but must have the right type when present.
OPTIONAL = {
    "solution": (dict, type(None)),
    "explicit_y": (dict, type(None)),
    "normalized": (dict, type(None)),
    "verified": (bool,),
    "has_numeric": (bool,),
    "numeric_only": (bool,),
}

EXVIEW = {
    "plain": (str,),
    "pretty": (str,),
    "latex": (str,),
}

STEP_REQUIRED = {
    "title": (str,),
    "note": (str,),
}
# Additive fields: older calculus sections still write `title`/`note` prose and
# omit the catalogue keys; `StepView.fromJson` defaults them to empty.
STEP_OPTIONAL = {
    "title_key": (str,),
    "note_key": (str,),
    "params": (dict,),
}
CHECK_REQUIRED = {
    "name": (str,),
    "ok": (bool,),
    "detail": (str,),
}


def _type_name(expected) -> str:
    names = {bool: "bool", str: "string", int: "int", float: "number",
             list: "array", dict: "object", type(None): "null"}
    return " or ".join(names.get(t, getattr(t, "__name__", str(t))) for t in expected)


def _check_types(obj: dict, spec: dict, where: str, problems: list[str]) -> None:
    for key, expected in spec.items():
        if key not in obj:
            if expected is not None and type(None) not in expected:
                problems.append(f"{where}: missing {key}")
            continue
        value = obj[key]
        # bool is a subclass of int; reject it where an int is expected.
        ok = isinstance(value, expected) and not (
            isinstance(value, bool) and bool not in expected
        )
        if not ok:
            problems.append(
                f"{where}: {key} is {type(value).__name__}, "
                f"expected {_type_name(expected)}"
            )


def _check_present_types(obj: dict, spec: dict, where: str, problems: list[str]) -> None:
    """Type-check only the keys that exist; never require them."""
    present = {key: value for key, value in spec.items() if key in obj}
    if present:
        _check_types(obj, present, where, problems)


def _exview(value, where: str, problems: list[str]) -> None:
    if value is None:
        return
    if not isinstance(value, dict):
        problems.append(f"{where}: expected an ExView object or null")
        return
    _check_types(value, EXVIEW, where, problems)


FIELD_REQUIRED = {
    "ok": (bool,),
    "mode": (str,),
    "rhs": (str,),
    "rhs_latex": (str,),
    "xmin": (int, float),
    "xmax": (int, float),
    "ymin": (int, float),
    "ymax": (int, float),
    "cols": (int,),
    "rows": (int,),
    "slopes": (list,),
    "curves": (list,),
}


def _validate_field(response: dict, where: str) -> list[str]:
    problems: list[str] = []
    _check_types(response, FIELD_REQUIRED, where, problems)
    slopes = response.get("slopes")
    if isinstance(slopes, list):
        if len(slopes) != response.get("rows"):
            problems.append(f"{where}: slopes has {len(slopes)} rows, expected {response.get('rows')}")
        for index, row in enumerate(slopes):
            if not isinstance(row, list):
                problems.append(f"{where}.slopes[{index}]: not an array")
                continue
            if len(row) != response.get("cols"):
                problems.append(f"{where}.slopes[{index}]: {len(row)} columns, expected {response.get('cols')}")
            if not all(v is None or isinstance(v, (int, float)) for v in row):
                problems.append(f"{where}.slopes[{index}]: non-numeric slope")
    curves = response.get("curves")
    if isinstance(curves, list):
        for index, curve in enumerate(curves):
            here = f"{where}.curves[{index}]"
            if not isinstance(curve, dict):
                problems.append(f"{here}: not an object")
                continue
            if not all(isinstance(curve.get(k), (int, float)) for k in ("ic_x", "ic_y")):
                problems.append(f"{here}: ic_x and ic_y must be numbers")
            if not isinstance(curve.get("xs"), list) or not isinstance(curve.get("ys"), list):
                problems.append(f"{here}: xs and ys must be arrays")
            elif len(curve["xs"]) != len(curve["ys"]):
                problems.append(f"{here}: xs and ys differ in length")
    return problems


def validate_response(response, where: str = "response") -> list[str]:
    """Return human-readable contract violations; an empty list is a pass."""
    problems: list[str] = []
    if not isinstance(response, dict):
        return [f"{where}: response is not an object"]

    # `field` answers with the sampled grid, not with a solution envelope.
    if response.get("mode") == "field" and response.get("ok") is True:
        return _validate_field(response, where)

    _check_types(response, REQUIRED, where, problems)
    _check_present_types(response, OPTIONAL, where, problems)
    for key in set(REQUIRED) | set(OPTIONAL):
        if key in response and any(
            isinstance(response[key], t) for t in REQUIRED.get(key, ())
        ) is False and key in REQUIRED:
            continue  # already reported by _check_types

    if isinstance(response.get("time_ms"), int) and response["time_ms"] < 0:
        problems.append(f"{where}: time_ms is negative")

    # An error always names a stable code; the app localises `error.<code>`.
    if response.get("ok") is False and not response.get("error_code"):
        problems.append(f"{where}: failed response has no error_code")
    if response.get("ok") is True and response.get("error_code"):
        problems.append(f"{where}: successful response carries an error_code")

    _exview(response.get("solution"), f"{where}.solution", problems)
    _exview(response.get("explicit_y"), f"{where}.explicit_y", problems)
    _exview(response.get("normalized"), f"{where}.normalized", problems)

    if response.get("is_explicit") is True and response.get("explicit_y") is None:
        problems.append(f"{where}: is_explicit without explicit_y")

    steps = response.get("steps")
    if isinstance(steps, list):
        for index, step in enumerate(steps):
            here = f"{where}.steps[{index}]"
            if not isinstance(step, dict):
                problems.append(f"{here}: not an object")
                continue
            _check_types(step, STEP_REQUIRED, here, problems)
            _check_present_types(step, STEP_OPTIONAL, here, problems)
            _exview(step.get("math"), f"{here}.math", problems)
            if not step.get("title") and not step.get("title_key"):
                problems.append(f"{here}: has neither title nor title_key")

    checks = response.get("checks")
    if isinstance(checks, list):
        for index, check in enumerate(checks):
            here = f"{where}.checks[{index}]"
            if not isinstance(check, dict):
                problems.append(f"{here}: not an object")
                continue
            _check_types(check, CHECK_REQUIRED, here, problems)
            if not check.get("name") and not check.get("name_key"):
                problems.append(f"{here}: has neither name nor name_key")

    for key in ("warnings", "assumptions"):
        value = response.get(key)
        if isinstance(value, list) and not all(isinstance(v, str) for v in value):
            problems.append(f"{where}: {key} must contain strings")

    # A closed form may not carry an unevaluated integral in the answer.
    solution = response.get("solution")
    if (
        response.get("closed_form") is True
        and isinstance(solution, dict)
        and "Integral(" in str(solution.get("plain", ""))
    ):
        problems.append(f"{where}: closed_form=true but the solution has Integral()")

    return problems


def load_corpus() -> list[tuple[str, dict]]:
    """Every fixed request that the repository ships for the engine."""
    cases: list[tuple[str, dict]] = []
    corpus = ROOT / "testdata" / "corpus.json"
    for index, entry in enumerate(json.loads(corpus.read_text(encoding="utf-8"))):
        cases.append(
            (
                f"corpus[{index}] {entry['input']}",
                {"mode": "ode", "input": entry["input"], "x": "x", "y": "y"},
            )
        )
    brief = ROOT / "testdata" / "brief_cases.json"
    for entry in json.loads(brief.read_text(encoding="utf-8")):
        request = dict(entry["request"])
        cases.append((f"brief[{entry['id']}]", request))
    return cases


def main() -> int:
    import sys

    sys.path.insert(0, str(ROOT / "python" / "bughunt"))
    from harness import Engine  # noqa: PLC0415

    engine = Engine()
    problems: list[str] = []
    cases = load_corpus()
    for label, request in cases:
        payload = dict(request)
        payload.setdefault("lang", "en")
        try:
            response = engine.call(payload)
        except Exception as error:  # noqa: BLE001
            problems.append(f"{label}: no response: {error}")
            continue
        problems.extend(validate_response(response, label))

    for problem in problems:
        print(problem)
    print(
        f"contract: {len(cases)} responses, {len(problems)} violation(s)"
    )
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())

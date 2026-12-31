"""Replay every runnable example in docs/input/guide.md against the real core.

The input guide is task-oriented, so its examples are printed as two-column
tables: the cell text and the answer the notebook shows.  This script reads
those tables, sends each cell through the same C ABI the app uses, and fails
when the printed answer no longer matches.

Classification mirrors the notebook client:

* ``dsolve(...)``, ``ode(...)`` and ``pde(...)`` wrappers select a solver;
* a prime selects the ODE entry, a subscript or the partial sign the PDE entry;
* a lone matrix literal is answered by the determinant topic;
* an action whose answer is numeric by nature is asked in explicit numeric
  mode, the same retry the notebook performs after the strict policy blocks it;
* everything else goes to the general kernel in strict exact mode.

The definitions section is checked too: its fenced block builds the session
environment and every "`x` is `y`" sentence is executed against it.

Run:  python3 python/audit/check_input_guide.py
"""

from __future__ import annotations

import ctypes
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "python" / "bughunt"))

from harness import Engine  # noqa: E402

GUIDE = ROOT / "docs" / "input" / "guide.md"

# Tables under these headings are executable.  Prose tables elsewhere explain
# classifications, error messages and the action list, which are not examples.
RUNNABLE = {
    "Sixty seconds",
    "Numbers and operators",
    "Equations and inequalities",
    "Calculus",
    "Differential equations",
    "Partial differential equations",
    "Matrices and linear algebra",
    "Discrete mathematics",
    "Probability and statistics",
}

NUMERIC_ACTION = re.compile(
    r"^(evalf|norm_|poisson_|gamma_cdf|beta_cdf|chi2_|t_|f_cdf|exp_cdf|"
    r"weibull_cdf|lognormal_cdf|describe|pearson|spearman|linreg|multireg|"
    r"ztest|ttest|chisq_|anova|ci_mean)(?=\w*\s*\()"
)
ODE_TEXT = re.compile(r"y\s*['\u2032\u2019\u2033\u2034]|dy\s*/\s*dx")
PDE_TEXT = re.compile(
    r"[A-Za-z]\w*\s*_\s*(?:\{[^}]*[xyt][^}]*\}|[xyt]+)(?![A-Za-z0-9_])"
)


def table_cells(line: str):
    """Split one markdown table row, keeping escaped pipes inside code spans."""
    body = line.strip()[1:-1].replace(r"\|", "\x00")
    return [cell.strip().replace("\x00", "|") for cell in body.split("|")]


def code_span(cell: str):
    """A cell is a single code span, optionally followed by a short note."""
    match = re.fullmatch(r"`([^`]+)`(?:\s+\(.*\))?", cell)
    return match.group(1) if match else None


def normalize(text: str) -> str:
    """Fold LaTeX escapes and spacing so a readable cell matches the ABI."""
    text = text.replace(r"\varnothing", "\u2205")
    text = text.replace(r"\infty", "inf")
    text = text.replace(r"\cup", "\u222a")
    text = text.replace("\\ ", "").replace("\\,", "")
    text = text.replace("\\", "")
    text = text.replace("\u2212", "-").replace("\u00b7", "*")
    return re.sub(r"\s+", "", text)


def variable_for(text: str) -> str:
    for name in ("x", "t", "z", "y"):
        if re.search(rf"(?<![A-Za-z]){name}(?![A-Za-z])", text):
            return name
    return "x"


def matrix_text(text: str) -> str:
    value = text.replace("[[", "").replace("]]", "")
    value = value.replace("],[", ";").replace("], [", ";").replace("][", ";")
    return value.replace("[", "").replace("]", "").strip()


def run_kernel(engine: Engine, expression: str, expected: str, mode: str):
    payload = {
        "expression": expression,
        "action": "auto",
        "mode": mode,
        "x": variable_for(expression),
    }
    pointer = engine.lib.calc_kernel_eval_json(json.dumps(payload).encode())
    try:
        response = json.loads(ctypes.string_at(pointer).decode())
    finally:
        engine.lib.calc_kernel_free_string(pointer)
    actual = (response.get("result_expr") or "").strip()
    if not response.get("ok"):
        return False, (
            f"failed: {response.get('diagnostic_code') or response.get('error')}"
        )
    return normalize(actual) == normalize(expected), actual


def run_mode(engine: Engine, mode: str, text: str, expected: str):
    response = engine.call({"mode": mode, "input": text, "lang": "en"})
    if not response.get("ok"):
        return False, (
            f"failed: {response.get('error_code') or response.get('error')}"
        )
    actual = ((response.get("solution") or {}).get("plain") or "").strip()
    return normalize(actual) == normalize(expected), actual


def run_matrix(engine: Engine, text: str, expected: str):
    response = engine.call(
        {
            "mode": "topic",
            "topic": "linalg_det",
            "matrix": matrix_text(text),
            "lang": "en",
        }
    )
    if not response.get("ok"):
        return False, f"failed: {response.get('error_code')}"
    actual = ((response.get("solution") or {}).get("plain") or "").strip()
    return normalize(actual) == normalize(expected), actual


def execute(engine: Engine, cell: str, expected: str):
    wrapper = re.match(r"^(dsolve|ode|pde)\s*\(", cell, re.I)
    if wrapper and cell.endswith(")"):
        mode = "pde" if wrapper.group(1).lower() == "pde" else "ode"
        return run_mode(engine, mode, cell[wrapper.end() : -1].strip(), expected)
    if ODE_TEXT.search(cell):
        return run_mode(engine, "ode", cell, expected)
    if "\u2202" in cell or PDE_TEXT.search(cell):
        return run_mode(engine, "pde", cell, expected)
    if cell.startswith("[[") and "=" not in cell:
        return run_matrix(engine, cell, expected)
    mode = (
        "explicit_numeric"
        if NUMERIC_ACTION.match(cell)
        else "strict_exact"
    )
    return run_kernel(engine, cell, expected, mode)


def table_examples(path: pathlib.Path):
    heading = ""
    in_fence = False
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.lstrip().startswith("```"):
            in_fence = not in_fence
            continue
        if in_fence:
            continue
        match = re.match(r"^(#{2,3})\s+(.*?)\s*$", line)
        if match:
            heading = re.sub(r"^\d+(?:\.\d+)*\.\s+", "", match.group(2))
            continue
        if heading not in RUNNABLE or not line.strip().startswith("|"):
            continue
        cells = table_cells(line)
        if len(cells) != 2:
            continue
        expression = code_span(cells[0])
        expected = code_span(cells[1])
        if expression is None or expected is None:
            continue
        yield heading, expression, expected


def definition_examples(path: pathlib.Path):
    text = path.read_text(encoding="utf-8")
    section = text.split("## 11.", 1)[1].split("## 12.", 1)[0]
    block = re.search(r"```\n(.*?)```", section, re.S)
    if not block:
        return None, []
    variables: dict[str, str] = {}
    functions: dict[str, dict] = {}
    for line in block.group(1).splitlines():
        line = line.strip()
        if not line:
            continue
        match = re.fullmatch(r"(\w+)\s*:=\s*(.+)", line)
        if match:
            variables[match.group(1)] = match.group(2).strip()
            continue
        match = re.fullmatch(r"(\w+)\((\w+)\)\s*:=\s*(.+)", line)
        if match:
            functions[match.group(1)] = {
                "params": [match.group(2)],
                "body": match.group(3).strip(),
            }
            continue
        return None, []
    env = {"variables": variables, "functions": functions}
    pairs = [
        (match.group(1), match.group(2))
        for match in re.finditer(r"`([^`]+)` is `([^`]+)`", section)
    ]
    return env, pairs


def main() -> int:
    engine = Engine()
    engine.lib.calc_kernel_eval_json.argtypes = [ctypes.c_char_p]
    engine.lib.calc_kernel_eval_json.restype = ctypes.c_void_p
    engine.lib.calc_kernel_free_string.argtypes = [ctypes.c_void_p]
    engine.lib.calc_kernel_free_string.restype = None

    problems: list[str] = []
    counts: dict[str, int] = {}
    total = 0
    for heading, expression, expected in table_examples(GUIDE):
        total += 1
        counts[heading] = counts.get(heading, 0) + 1
        ok, actual = execute(engine, expression, expected)
        if not ok:
            problems.append(
                f"{heading}: {expression!r} prints {expected!r}, engine says {actual!r}"
            )

    env, pairs = definition_examples(GUIDE)
    if env is None:
        problems.append("definitions: could not read the fenced block")
    else:
        for expression, expected in pairs:
            total += 1
            payload = {
                "expression": expression,
                "action": "auto",
                "mode": "strict_exact",
                "x": variable_for(expression),
                "env": env,
            }
            pointer = engine.lib.calc_kernel_eval_json(
                json.dumps(payload).encode()
            )
            try:
                response = json.loads(ctypes.string_at(pointer).decode())
            finally:
                engine.lib.calc_kernel_free_string(pointer)
            actual = (response.get("result_expr") or "").strip()
            if not response.get("ok") or normalize(actual) != normalize(expected):
                problems.append(
                    f"definitions: {expression!r} should be {expected!r}, "
                    f"engine says {actual!r}"
                )

    for heading in RUNNABLE:
        if not counts.get(heading):
            problems.append(f"{heading}: no runnable examples were found")
    if total < 80:
        problems.append(f"only {total} examples were found, expected at least 80")

    if problems:
        for problem in problems:
            print(problem)
        print(f"check_input_guide: {len(problems)} problem(s) in {total} examples")
        return 1
    print(f"check_input_guide: {total} examples OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

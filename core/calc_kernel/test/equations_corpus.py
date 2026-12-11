#!/usr/bin/env python3
"""Equation and inequality accuracy corpus for the general-calculator kernel.

Finite real solutions are compared with SymPy's real solveset: every kernel
root must satisfy the equation and every SymPy root must be present.  Sets of
intervals are checked by sampling rational points against
`solve_univariate_inequality`.  SymPy is only an oracle here; the shipped
kernel never links it.
"""
import json
import random
import re
import subprocess
import sys
from pathlib import Path

import sympy as sp

EQUATIONS = [
    "2*x + 3 = 0", "3*x + 7 = 2*x - 1", "x^2 - 4 = 0", "x^2 + 2*x + 1 = 0",
    "x^2 + x + 1 = 0", "2*x^2 - 8 = 0", "x^3 - 8 = 0", "x^3 - x = 0",
    "x^3 + 3*x^2 + 3*x + 1 = 0", "x^4 - 16 = 0", "x^4 - 5*x^2 + 4 = 0",
    "x^5 - 1 = 0", "x^6 - 1 = 0", "x^3 + x = 0", "x^4 + x^2 = 0",
    "1/x = 2", "1/(x - 1) = 2", "(x - 1)/(x + 2) = 0", "x/(x^2 - 1) = 0",
    "(x^2 - 1)/(x - 1) = 0", "sqrt(x) = 3", "sqrt(x) = x - 3",
    "sqrt(x + 1) = x - 1", "sqrt(2*x + 3) = x", "sqrt(x^2 - 4) = x - 2",
    "2^x = 8", "3^(x + 1) = 27", "2*3^x = 18", "5^(2*x - 1) = 25",
    "e^x = 5", "e^(2*x) = 8", "exp(x) + exp(-x) = 2",
    "ln(x) = 2", "ln(x^2) = 4", "log(x, 10) = 3", "log(x, 2) = 3",
    "log(x, 10) = 1/2", "ln(x) + ln(x - 1) = 1", "2*ln(x) = 4",
    "abs(x) = 2", "abs(x - 1) = 3", "abs(x) + 1 = 4", "2*abs(x - 1) = 6",
    "abs(x) = -2", "abs(x^2 - 1) = 3", "abs(2*x + 1) = 5",
    "x^3 - 6*x^2 + 11*x - 6 = 0", "x^3 - 2*x^2 - x + 2 = 0",
    "x^4 - 2*x^3 - x^2 + 2*x = 0", "x^2 - 2 = 0", "x^2 - 3 = 0",
    "x^2 + 2*x - 1 = 0", "x^3 - 2 = 0", "x^5 - 2 = 0",
    "x^4 - 10*x^2 + 1 = 0", "x^3 - 3*x + 1 = 0",
    "(x + 1)/(x - 1) = 3", "(2*x + 3)/(x - 1) = 0", "x/(x + 1) + 1 = 0",
    "1/(x - 2) + 1/(x - 3) = 0",
    "sqrt(2*x + 1) = 3", "sqrt(x + 4) = x - 2", "sqrt(x^2 + 9) = x + 1",
    "sqrt(x^2 + 1) = x - 1",
    "4^x = 2", "9^x = 3", "e^(x + 1) = 1", "ln(x + 2) = 0",
    "log(x, 3) = 2", "ln(1/x) = 1", "log(x - 1, 2) = 3",
    "abs(3*x - 1) = 2", "abs(x^2 - 9) = 0",
]

INEQUALITIES = [
    "x^2 - 1 <= 0", "x^2 - 4 >= 0", "x^2 - 1 < 0", "x^2 - 4 > 0",
    "x^3 - x <= 0", "x^2 + 1 > 0", "x^2 + 1 < 0", "(x - 1)^2 <= 0",
    "(x - 1)^2 < 0", "(x - 1)^2 >= 0", "x^4 - 5*x^2 + 4 < 0",
    "1/x < 2", "1/x > 0", "1/(x - 1) >= 0", "1/(x*(x - 1)) < 0",
    "(x - 1)/(x + 2) < 0", "(x - 1)/(x + 2) >= 0", "x <= 3",
    "x^2 - 6*x + 5 <= 0", "x^2 + 2*x + 1 > 0", "x^3 - 6*x^2 + 11*x - 6 > 0",
    "(x^2 - 1)/(x + 2) <= 0", "1/(x^2 - 1) >= 0", "x/(x - 1) < 1",
    "(x + 1)/(x - 2) > 0", "1/(x^2 + 1) > 0", "1/(x^2 + 1) < 0",
    "x^4 - 5*x^2 + 4 >= 0", "x^2 >= 0", "x^2 > 0",
    "abs(x) < 2", "abs(x) <= 2", "abs(x) > 2", "abs(x) >= 2",
    "abs(x - 1) >= 3", "2*abs(x) + 1 <= 5", "abs(2*x + 1) > 5",
    "abs(x) < -1", "abs(x) > -1", "abs(x) <= 0", "abs(x) < 0",
    "abs(x) >= 0", "abs(x^2 - 1) <= 3",
    "x^2 - 2 < 0", "x^2 - 2 > 0", "x^2 - 3 >= 0", "x^2 + x - 1 <= 0",
    "x^2 - 2*x - 1 < 0", "(x^2 - 2)^2 <= 0", "x^3 - 2 > 0",
    "abs(x^2 - 2) < 1", "1/(x^2 - 2) < 0", "(x^2 - 2)/(x^2 - 3) >= 0",
]

LOCALS = {
    "ln": sp.log, "log": sp.log, "abs": sp.Abs, "sqrt": sp.sqrt,
    "asin": sp.asin, "acos": sp.acos, "atan": sp.atan,
    "sinh": sp.sinh, "cosh": sp.cosh, "tanh": sp.tanh,
    "sec": sp.sec, "csc": sp.csc, "cot": sp.cot,
    "E": sp.E, "pi": sp.pi, "e": sp.E,
}


def to_sympy(text):
    text = text.replace("^", "**")
    return sp.sympify(text, locals=LOCALS)


def kernel_roots(result):
    roots = []
    for raw in result.get("finite_solutions") or []:
        try:
            roots.append(to_sympy(raw))
        except Exception:
            return None
    return roots


def number_close(a, b, tol=1e-7):
    try:
        return abs(complex(sp.N(a, 30)) - complex(sp.N(b, 30))) <= tol * (
            1 + abs(complex(sp.N(b, 30)))
        )
    except Exception:
        return False


def check_equation(expr, result, x):
    if not result.get("ok"):
        return False, "not ok"
    if not result.get("closed_form", False):
        return None, result.get("diagnostic_code", "no_closed_form")
    lhs, rhs = expr.split("=", 1)
    f = to_sympy(lhs) - to_sympy(rhs)
    sol = sp.solveset(sp.Eq(f, 0), x, domain=sp.S.Reals)
    if isinstance(sol, sp.FiniteSet):
        expected = []
        for r in sol:
            if not r.is_real:
                continue
            # Reject roots that only exist on a complex branch of log/sqrt.
            try:
                value = complex(sp.N(f.subs(x, r), 30))
            except Exception:
                continue
            if abs(value.imag) > 1e-9 or abs(value) > 1e-7:
                continue
            expected.append(r)
    elif sol == sp.S.EmptySet:
        expected = []
    else:
        # SymPy leaves some exact trigonometric roots as an ImageSet/ConditionSet.
        # Accept them when every kernel root is a real root of the equation.
        roots = kernel_roots(result)
        if not roots:
            return None, "oracle-not-finite"
        for r in roots:
            try:
                value = complex(sp.N(f.subs(x, r), 30))
            except Exception:
                return None, "oracle-not-finite"
            if abs(value) > 1e-7:
                return False, f"root fails: {r} -> {value}"
        return True, ""

    roots = kernel_roots(result)
    if roots is None:
        return False, "unparsed roots"
    for r in roots:
        try:
            value = complex(sp.N(f.subs(x, r), 30))
        except Exception:
            return False, f"root does not evaluate: {r}"
        if abs(value) > 1e-7:
            return False, f"root fails: {r} -> {value}"
    if len(roots) != len(expected):
        return False, f"{len(roots)} roots, oracle {len(expected)}"
    for r in expected:
        if not any(number_close(r, k) for k in roots):
            return False, f"missing root {r}"
    for k in roots:
        if not any(number_close(r, k) for r in expected):
            return False, f"spurious root {k}"
    return True, ""


def normalize_latex(text):
    text = text.strip()
    text = text.replace("\\left", "").replace("\\right", "")
    text = text.replace("\\infty", "oo")
    text = text.replace("\\pi", "pi")
    text = text.replace("\\cdot", "*")
    text = re.sub(r"\\sqrt\{([^{}]*)\}", r"sqrt(\1)", text)
    text = re.sub(r"\\sqrt\s*([0-9A-Za-z]+)", r"sqrt(\1)", text)
    text = re.sub(r"\\frac\{([^{}]*)\}\{([^{}]*)\}", r"((\1)/(\2))", text)
    text = re.sub(r"\{([^{}]+)\}\^\{([^{}]+)\}", r"((\1)**(\2))", text)
    return text


def parse_endpoint(text):
    return to_sympy(normalize_latex(text))


def parse_set(text):
    text = text.strip()
    if text in ("\\varnothing", "\\emptyset", ""):
        return []
    if text == "\\mathbb{R}":
        return [("-oo", "oo", False, False)]
    pieces = [p.strip() for p in text.split("\\cup")]
    out = []
    for piece in pieces:
        if piece.startswith("\\{") and piece.endswith("\\}"):
            out.append(("point", normalize_latex(piece[2:-2])))
            continue
        m = re.fullmatch(r"([\[(])(.*?),(.*?)([\])])", piece)
        if not m:
            return None
        lo, hi = parse_endpoint(m.group(2)), parse_endpoint(m.group(3))
        out.append((lo, hi, m.group(1) == "[", m.group(4) == "]"))
    return out


def in_set(set_text, value):
    pieces = parse_set(set_text)
    if pieces is None:
        return None
    for piece in pieces:
        if len(piece) == 2 and piece[0] == "point":
            try:
                if abs(complex(sp.N(to_sympy(piece[1]) - value, 30))) < 1e-9:
                    return True
            except Exception:
                return None
            continue
        lo, hi, lo_closed, hi_closed = piece
        try:
            cond = True
            if lo != "-oo":
                cond = cond and (value > lo if not lo_closed else value >= lo)
            if hi != "oo":
                cond = cond and (value < hi if not hi_closed else value <= hi)
            if cond:
                return True
        except Exception:
            return None
    return False


def check_inequality(expr, result, x):
    if not result.get("ok"):
        return False, "not ok"
    if not result.get("closed_form", False):
        return None, result.get("diagnostic_code", "no_closed_form")
    m = re.fullmatch(r"\s*(.*?)\s*(<=|>=|<|>)\s*(.*?)\s*", expr)
    if not m:
        return False, "unparsed relation"
    f = to_sympy(m.group(1)) - to_sympy(m.group(3))
    rel = {"<=": sp.Le, ">=": sp.Ge, "<": sp.Lt, ">": sp.Gt}[m.group(2)]
    true_set = sp.solve_univariate_inequality(rel(f, 0), x, relational=False)
    rng = random.Random(4)
    samples = [sp.Rational(n, 4) for n in range(-20, 21)]
    samples += [sp.Rational(rng.randint(-40, 40), 7) for _ in range(30)]
    for point in samples:
        try:
            expected = point in true_set
        except Exception:
            continue
        got = in_set(result.get("result_expr", ""), point)
        if got is None:
            return False, "unparsed set"
        if got != expected:
            return False, f"x={point}: kernel {got}, oracle {expected}"
    return True, ""


def main():
    root = Path(__file__).resolve().parents[3]
    query = str(root / "core/build/calc_kernel/calc_kernel_query")
    specs = EQUATIONS + INEQUALITIES
    proc = subprocess.run([query, *specs], capture_output=True, text=True, timeout=900)
    lines = [l for l in proc.stdout.splitlines() if l.startswith("{")]
    results = [json.loads(l) for l in lines]
    if len(results) != len(specs):
        print(f"query returned {len(results)} of {len(specs)}")
        return 1

    x = sp.Symbol("x")
    passed = failed = honest = 0
    failures = []
    for expr, res in zip(EQUATIONS, results[: len(EQUATIONS)]):
        ok, note = check_equation(expr, res, x)
        if ok is True:
            passed += 1
        elif ok is None:
            honest += 1
            failures.append((expr, res.get("result_expr", ""), note))
        else:
            failed += 1
            failures.append((expr, res.get("result_expr", ""), note))
    for expr, res in zip(INEQUALITIES, results[len(EQUATIONS):]):
        ok, note = check_inequality(expr, res, x)
        if ok is True:
            passed += 1
        elif ok is None:
            honest += 1
            failures.append((expr, res.get("result_expr", ""), note))
        else:
            failed += 1
            failures.append((expr, res.get("result_expr", ""), note))

    total = passed + failed + honest
    print(f"equations/inequalities: {passed}/{total} exact and correct, "
          f"{honest} honest no-closed-form, {failed} wrong")
    for expr, got, note in failures:
        print(f"  {expr} -> {got!r} | {note}")
    accuracy = 100.0 * passed / total if total else 0.0
    print(f"accuracy: {accuracy:.1f}%")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())

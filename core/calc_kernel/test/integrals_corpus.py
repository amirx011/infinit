#!/usr/bin/env python3
"""Exact integration accuracy corpus for the general-calculator kernel.

The kernel must return a closed form; SymPy is used only here as an
independent oracle.  A result passes when the derivative of the kernel answer
equals the integrand (symbolically after simplification, or numerically at
several regular points).
"""
import json
import random
import re
import subprocess
import sys
from pathlib import Path

import sympy as sp

CASES = [
    "x^2", "x^5", "1/x", "1/x^2", "sqrt(x)", "x^(3/2)", "x^(1/3)",
    "1/sqrt(x)", "2*x + 3", "(3*x + 2)^5", "1/(2*x + 1)",
    "x/(x^2 + 1)", "x^2/(x^3 + 1)", "(2*x + 1)/(x^2 + x + 1)",
    "1/(x^2 + 1)", "1/(x^2 + 4)", "1/(x^2 - 1)", "1/(x^2 - 4)",
    "1/(x*(x + 1))", "(x + 1)/(x^2 - 1)",
    "sin(x)", "cos(x)", "sin(3*x)", "cos(2*x + 1)", "tan(x)",
    "sin(x)^2", "cos(x)^2", "sin(x)^3", "cos(x)^3", "tan(x)^2",
    "sin(x)*cos(x)", "sin(2*x)*cos(3*x)",
    "exp(x)", "exp(3*x)", "exp(-x)", "x*exp(x)", "x^2*exp(x)",
    "exp(x)*sin(x)", "exp(x)*cos(x)", "exp(-x)*sin(2*x)",
    "ln(x)", "x*ln(x)", "ln(x)/x", "ln(x)^2",
    "x*sin(x)", "x*cos(x)", "x^2*sin(x)",
    "sqrt(1 - x^2)", "sqrt(x^2 + 1)", "x/sqrt(1 - x^2)",
    "1/sqrt(1 - x^2)", "1/sqrt(x^2 + 1)", "1/(x^2 + 2*x + 2)",
    "exp(-x^2)", "x*exp(-x^2)", "1/(1 + exp(x))", "1/(1 + exp(-x))",
    "sinh(x)", "cosh(x)", "tanh(x)", "x/(1 + x^4)",
    "1/(x*ln(x))", "sec(x)^2", "sec(x)*tan(x)", "csc(x)^2",
    # second batch
    "(x^2 + 1)/x", "x^3/(x^2 + 1)", "1/(x^3 + 1)", "1/(x^3 - 1)",
    "(x^2 + 2*x + 3)/(x + 1)", "sin(x)/cos(x)^2", "cos(x)/sin(x)^2",
    "sin(x)^4", "cos(x)^4", "sin(x)^2*cos(x)^2", "tan(x)^3",
    "1/sin(x)", "1/cos(x)", "1/(1 + cos(x))", "1/(1 - cos(x))",
    "exp(x)/(1 + exp(x))", "exp(2*x)/(1 + exp(x))", "x*exp(-x^2)",
    "ln(x)/x^2", "x^2*ln(x)", "atan(x)", "asin(x)", "x*atan(x)",
    "sinh(x)^2", "cosh(x)^2", "1/(1 + x^2)^2", "x^2/(x^2 + 1)",
    "1/(x^2 + 4*x + 13)", "(2*x + 3)/(x^2 + 4*x + 13)",
    "sqrt(4 - x^2)", "1/sqrt(4 - x^2)", "x^3*exp(-x^2)",
    "sec(x)^3", "sin(x)*exp(2*x)", "exp(x)*cos(2*x)",
]

LOCALS = {
    "ln": sp.log, "log": sp.log, "abs": sp.Abs, "sqrt": sp.sqrt,
    "asin": sp.asin, "acos": sp.acos, "atan": sp.atan,
    "sinh": sp.sinh, "cosh": sp.cosh, "tanh": sp.tanh,
    "erf": sp.erf, "E": sp.E, "pi": sp.pi,
}


def to_sympy(text):
    # |u| only affects the sign of the antiderivative on each interval; drop
    # it before sympify so SymPy does not rewrite ln|exp(x)| as re(x).
    text = text.replace("abs(", "(")
    text = text.replace("^", "**")
    text = re.sub(r"(?<![A-Za-z_])e(?![A-Za-z_])", "E", text)
    return sp.sympify(text, locals=LOCALS)


def drop_abs(e):
    return e.replace(sp.Abs, lambda z: z)


def equivalent(anti, integrand, x):
    try:
        d = sp.diff(drop_abs(anti), x)
        diff = sp.simplify(sp.trigsimp(sp.expand(d - integrand)))
        if diff == 0:
            return True, ""
    except Exception as exc:
        diff = None
        err = str(exc)
    else:
        err = ""
    # Numerical fallback at regular points.
    random.seed(7)
    ok = 0
    for _ in range(12):
        t = random.uniform(0.3, 1.3)
        try:
            a = complex(sp.N(anti.subs(x, t), 30))
            b = complex(sp.N(integrand.subs(x, t), 30))
            g = complex(sp.N(sp.diff(anti, x).subs(x, t), 30))
            if abs(g - b) < 1e-8 * (1 + abs(b)) and abs(a.imag) < 1e-6:
                ok += 1
        except Exception:
            pass
    return ok >= 8, err


def main():
    root = Path(__file__).resolve().parents[3]
    query = str(root / "core/build/calc_kernel/calc_kernel_query")
    specs = [f"integral({c}, x)" for c in CASES]
    proc = subprocess.run([query, *specs], capture_output=True, text=True, timeout=1800)
    lines = [l for l in proc.stdout.splitlines() if l.startswith("{")]
    results = [json.loads(l) for l in lines]
    if len(results) != len(CASES):
        print(f"query returned {len(results)} of {len(CASES)}")
        return 1

    x = sp.Symbol("x")
    passed = failed = 0
    failures = []
    for expr, res in zip(CASES, results):
        got = res.get("result_expr", "")
        closed = res.get("closed_form", False)
        if not closed or not got:
            failed += 1
            failures.append((expr, got, res.get("diagnostic_code", "")))
            continue
        try:
            anti = to_sympy(got)
            target = to_sympy(expr)
        except Exception as exc:
            failed += 1
            failures.append((expr, got, f"parse: {exc}"))
            continue
        ok, err = equivalent(anti, target, x)
        if ok:
            passed += 1
        else:
            failed += 1
            failures.append((expr, got, err))

    total = passed + failed
    print(f"integrals: {passed}/{total} passed")
    for expr, got, note in failures:
        print(f"FAIL {expr} -> {got!r} | {note}")
    accuracy = 100.0 * passed / total if total else 0.0
    print(f"accuracy: {accuracy:.1f}%")
    return 0 if accuracy >= 95.0 else 1


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Fu trigonometric simplification accuracy corpus for the kernel.

Each case is an identity: the kernel simplifies the input and SymPy checks
that the answer differs from the input by zero.  SymPy is only an oracle in
this development script; the shipped kernel never links it.
"""
import json
import random
import re
import subprocess
import sys
from pathlib import Path

import sympy as sp

CASES = [
    "sin(x)^2 + cos(x)^2",
    "1 + tan(x)^2 - sec(x)^2",
    "sec(x)^2 - tan(x)^2",
    "sin(2*x) - 2*sin(x)*cos(x)",
    "cos(2*x) - (cos(x)^2 - sin(x)^2)",
    "cos(2*x) - (1 - 2*sin(x)^2)",
    "cos(2*x) - (2*cos(x)^2 - 1)",
    "sin(x)^2 - (1 - cos(2*x))/2",
    "cos(x)^2 - (1 + cos(2*x))/2",
    "sin(3*x) - (3*sin(x) - 4*sin(x)^3)",
    "cos(3*x) - (4*cos(x)^3 - 3*cos(x))",
    "tan(x)*cos(x) - sin(x)",
    "cot(x)*sin(x) - cos(x)",
    "sin(x)/cos(x) - tan(x)",
    "cos(x)/sin(x) - cot(x)",
    "sec(x)*cos(x) - 1",
    "csc(x)*sin(x) - 1",
    "cot(x)*tan(x) - 1",
    "sin(x + pi/2) - cos(x)",
    "cos(x + pi/2) + sin(x)",
    "sin(pi/2 - x) - cos(x)",
    "cos(pi/2 - x) - sin(x)",
    "sin(x + pi) + sin(x)",
    "cos(x + pi) + cos(x)",
    "sin(-x) + sin(x)",
    "cos(-x) - cos(x)",
    "tan(-x) + tan(x)",
    "sin(x - pi/2) + cos(x)",
    "cos(x - pi/2) - sin(x)",
    "sin(x + 2*pi) - sin(x)",
    "cos(x + 2*pi) - cos(x)",
    "sin(x)^4 + cos(x)^4 - (3 + cos(4*x))/4",
    "sin(x)^2*cos(x)^2 - (1 - cos(4*x))/8",
    "(sin(x) + cos(x))^2 - (1 + sin(2*x))",
    "(sin(x) - cos(x))^2 - (1 - sin(2*x))",
    "tan(2*x) - 2*tan(x)/(1 - tan(x)^2)",
    "tan(x + pi/4) - (1 + tan(x))/(1 - tan(x))",
    "sin(2*x)/2 - sin(x)*cos(x)",
    "cos(2*x) + 1 - 2*cos(x)^2",
    "sin(x)*cos(x)*2 - sin(2*x)",
    "sin(x)^2 - 1 + cos(x)^2",
    "1 - sin(x)^2 - cos(x)^2",
    "sec(x)^2 - 1 - tan(x)^2",
    "csc(x)^2 - 1 - cot(x)^2",
    "sin(pi/6) - 1/2",
    "cos(pi/3) - 1/2",
    "tan(pi/4) - 1",
    "sin(pi/4) - sqrt(2)/2",
]

LOCALS = {
    "ln": sp.log, "log": sp.log, "abs": sp.Abs, "sqrt": sp.sqrt,
    "asin": sp.asin, "acos": sp.acos, "atan": sp.atan,
    "sinh": sp.sinh, "cosh": sp.cosh, "tanh": sp.tanh,
    "sec": sp.sec, "csc": sp.csc, "cot": sp.cot,
    "E": sp.E, "pi": sp.pi,
}


def to_sympy(text):
    text = text.replace("^", "**")
    text = re.sub(r"(?<![A-Za-z_])e(?![A-Za-z_])", "E", text)
    return sp.sympify(text, locals=LOCALS)


def equivalent(got, target, x):
    try:
        diff = sp.simplify(sp.trigsimp(got - target))
        if diff == 0:
            return True, ""
    except Exception as exc:
        return False, f"simplify: {exc}"
    # Numeric cross-check for forms SymPy leaves unevaluated.
    random.seed(11)
    ok = 0
    for _ in range(10):
        t = random.uniform(0.2, 1.2)
        try:
            a = complex(sp.N(got.subs(x, t), 30))
            b = complex(sp.N(target.subs(x, t), 30))
            if abs(a - b) < 1e-9 * (1 + abs(b)):
                ok += 1
        except Exception:
            pass
    return ok >= 8, "numeric mismatch"


def main():
    root = Path(__file__).resolve().parents[3]
    query = str(root / "core/build/calc_kernel/calc_kernel_query")
    specs = [f"simplify({c})" for c in CASES]
    proc = subprocess.run([query, *specs], capture_output=True, text=True, timeout=900)
    lines = [l for l in proc.stdout.splitlines() if l.startswith("{")]
    results = [json.loads(l) for l in lines]
    if len(results) != len(CASES):
        print(f"query returned {len(results)} of {len(CASES)}")
        return 1

    x = sp.Symbol("x")
    passed = failed = 0
    failures = []
    for expr, res in zip(CASES, results):
        got_text = res.get("result_expr", "")
        if not res.get("closed_form", False) or not got_text:
            failed += 1
            failures.append((expr, got_text, res.get("diagnostic_code", "")))
            continue
        try:
            got = to_sympy(got_text)
            target = to_sympy(expr)
        except Exception as exc:
            failed += 1
            failures.append((expr, got_text, f"parse: {exc}"))
            continue
        ok, note = equivalent(got, target, x)
        if ok:
            passed += 1
        else:
            failed += 1
            failures.append((expr, got_text, note))

    total = passed + failed
    print(f"trig: {passed}/{total} passed")
    for expr, got, note in failures:
        print(f"FAIL {expr} -> {got!r} | {note}")
    accuracy = 100.0 * passed / total if total else 0.0
    print(f"accuracy: {accuracy:.1f}%")
    return 0 if accuracy >= 95.0 else 1


if __name__ == "__main__":
    sys.exit(main())

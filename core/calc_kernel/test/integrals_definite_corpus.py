#!/usr/bin/env python3
"""Definite-integral accuracy corpus for the general-calculator kernel.

Each case compares the kernel answer with SymPy `integrate(f, (x, a, b))`
numerically at high precision.  Divergent cases must be reported as
`integral.divergent`; a numeric approximation is never accepted.  SymPy is an
oracle only; the shipped kernel never links it.
"""
import json
import subprocess
import sys
from pathlib import Path

import sympy as sp

CASES = [
    ("x^2", "0", "1"),
    ("x^3", "-2", "2"),
    ("1/(1 + x^2)", "0", "1"),
    ("x/(1 + x^4)", "0", "1"),
    ("x^2/(1 + x^6)", "0", "1"),
    ("1/x", "1", "2"),
    ("ln(x)", "1", "exp(1)"),
    ("exp(-x)", "0", "inf"),
    ("exp(-x^2)", "0", "1"),
    ("1/sqrt(x)", "0", "1"),
    ("sqrt(x)", "0", "4"),
    ("sin(x)", "0", "pi"),
    ("cos(x)", "0", "pi/2"),
    ("sin(x)^2", "0", "pi"),
    ("sin(x)^3", "0", "pi"),
    ("1/(1 + cos(x))", "0", "pi/2"),
    ("1/(1 - cos(x))", "pi/3", "pi/2"),
    ("1/x^2", "1", "inf"),
    ("1/x", "0", "1"),
    ("1/x^2", "-1", "1"),
    ("1/(x - 1)", "0", "2"),
    ("tan(x)", "0", "pi/2"),
    ("1/(1 + x^2)", "-inf", "inf"),
    ("exp(-x^2)", "-inf", "inf"),
    ("x*exp(-x)", "0", "inf"),
    ("x^2*exp(-x)", "0", "inf"),
    ("ln(x)/x", "1", "exp(1)"),
    ("1/(x*(x + 1))", "1", "inf"),
    ("exp(x)", "0", "1"),
    ("1/(x^2 + 4)", "0", "2"),
    ("sqrt(4 - x^2)", "0", "2"),
    ("1/sqrt(4 - x^2)", "0", "2"),
    ("x^2/(1 + x^4)", "0", "1"),
    ("1/(1 + x^4)", "0", "1"),
    ("x*ln(x)", "0", "1"),
]

LOCALS = {
    "ln": sp.log, "log": sp.log, "abs": sp.Abs, "sqrt": sp.sqrt,
    "asin": sp.asin, "acos": sp.acos, "atan": sp.atan,
    "sinh": sp.sinh, "cosh": sp.cosh, "tanh": sp.tanh,
    "sec": sp.sec, "csc": sp.csc, "cot": sp.cot,
    "exp": sp.exp, "E": sp.E, "e": sp.E, "pi": sp.pi, "inf": sp.oo,
}


def to_sympy(text):
    return sp.sympify(text.replace("^", "**"), locals=LOCALS)


def main():
    root = Path(__file__).resolve().parents[3]
    query = str(root / "core/build/calc_kernel/calc_kernel_query")
    specs = [
        f"integral({f}, x, {a}, {b})" if "inf" not in (a, b)
        else f"integral({f}, x, {a}, {b})"
        for f, a, b in CASES
    ]
    proc = subprocess.run([query, *specs], capture_output=True, text=True, timeout=1800)
    lines = [l for l in proc.stdout.splitlines() if l.startswith("{")]
    results = [json.loads(l) for l in lines]
    if len(results) != len(CASES):
        print(f"query returned {len(results)} of {len(CASES)}")
        return 1

    x = sp.Symbol("x")
    passed = failed = 0
    failures = []
    for (expr, a, b), res in zip(CASES, results):
        got = res.get("result_expr", "")
        closed = res.get("closed_form", False)
        expected = None
        try:
            expected = sp.integrate(to_sympy(expr), (x, to_sympy(a), to_sympy(b)))
        except Exception:
            expected = None
        divergent = expected is sp.nan or expected in (sp.oo, -sp.oo, sp.zoo)
        if divergent:
            if res.get("diagnostic_code") == "integral.divergent" or got == "divergent":
                passed += 1
            else:
                failed += 1
                failures.append((expr, a, b, got, "expected divergence"))
            continue
        if not closed or not got:
            failed += 1
            failures.append((expr, a, b, got, res.get("diagnostic_code", "")))
            continue
        try:
            value = complex(sp.N(to_sympy(got), 30))
            target = complex(sp.N(expected, 30))
        except Exception as exc:
            failed += 1
            failures.append((expr, a, b, got, f"parse: {exc}"))
            continue
        if abs(value - target) <= 1e-10 * (1 + abs(target)):
            passed += 1
        else:
            failed += 1
            failures.append((expr, a, b, got, f"{value} vs {target}"))

    total = passed + failed
    print(f"definite integrals: {passed}/{total} passed")
    for expr, a, b, got, note in failures:
        print(f"FAIL integral({expr}, x, {a}, {b}) -> {got!r} | {note}")
    accuracy = 100.0 * passed / total if total else 0.0
    print(f"accuracy: {accuracy:.1f}%")
    return 0 if accuracy >= 95.0 else 1


if __name__ == "__main__":
    sys.exit(main())

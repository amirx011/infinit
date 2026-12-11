#!/usr/bin/env python3
"""Gruntz limits accuracy corpus for the general-calculator kernel.

The kernel answers every limit symbolically.  SymPy is imported only by this
development script as an independent oracle: it is never linked into the
kernel or the app.

Build the query tool first::

    cmake --build core/build --target calc_kernel_query
    python3 core/calc_kernel/test/limits_corpus.py

Exit status is 0 when accuracy is at least 95% and 1 otherwise.
"""
import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

try:
    import sympy as sp
except ImportError:  # pragma: no cover - development-only dependency
    print("limits_corpus.py needs sympy (pip install sympy)")
    raise SystemExit(2)

CASES = [
    # rational / polynomial at infinity
    ("(3*x^2 + 2*x + 1)/(x^2 - 5)", "oo"),
    ("(x^3 + 1)/(2*x^3 - x)", "oo"),
    ("(2*x + 1)/(x^2 + 3)", "oo"),
    ("(x^4 - 1)/(x^2 + 1)", "oo"),
    ("(5*x^2 - 3)/(x + 2)", "oo"),
    ("(x + 1)^10/(x^10 - 1)", "oo"),
    ("(sqrt(x) + 1)/(sqrt(x) - 1)", "oo"),
    ("(x^2 + 1)/(x^3 - x)", "oo"),
    ("1/(x^3 + x)", "oo"),
    ("(3*x^5 - 2)/(7*x^5 + x^2)", "-oo"),
    ("(x^2 + 1)/(x + 1)", "-oo"),
    ("x^3 + 2*x", "-oo"),
    ("(2*x^3 + 1)/(x^2 - 1)", "-oo"),
    ("(x + 1)/(sqrt(x^2 + 1))", "oo"),
    ("(x + 1)/(sqrt(x^2 + 1))", "-oo"),
    ("(2*x^2 + 1)/(3*x^2 - 4)", "0"),
    ("(x^5 + x)/(x^6 + 1)", "0"),
    ("(x + sin(x))/(x - sin(x))", "oo"),
    ("(x + cos(x))/x", "oo"),
    # 0/0 at zero
    ("sin(x)/x", "0"),
    ("tan(x)/x", "0"),
    ("(1 - cos(x))/x^2", "0"),
    ("(1 - cos(x))/x", "0"),
    ("(exp(x) - 1)/x", "0"),
    ("(exp(2*x) - 1)/x", "0"),
    ("ln(1 + x)/x", "0"),
    ("ln(1 + 3*x)/x", "0"),
    ("(sqrt(1 + x) - 1)/x", "0"),
    ("(sqrt(x + 4) - 2)/x", "0"),
    ("(x - sin(x))/x^3", "0"),
    ("(tan(x) - x)/x^3", "0"),
    ("(sin(x) - x)/x^3", "0"),
    ("(1 - cos(x))/sin(x)", "0"),
    ("sin(3*x)/sin(5*x)", "0"),
    ("sin(x^2)/(x*sin(x))", "0"),
    ("(exp(x) - 1 - x)/x^2", "0"),
    ("(ln(1 + x) - x)/x^2", "0"),
    ("(1 - cos(x)^2)/x^2", "0"),
    ("tan(2*x)/x", "0"),
    ("(exp(x) - exp(-x))/x", "0"),
    ("(1 + x)^(1/x)", "0"),
    ("x*ln(x)", "0+"),
    # exponential / logarithmic growth
    ("exp(x)/x^100", "oo"),
    ("exp(x)/x^x", "oo"),
    ("x^100/exp(x)", "oo"),
    ("exp(2*x)/exp(x)", "oo"),
    ("exp(sqrt(x))/x", "oo"),
    ("ln(x)/x", "oo"),
    ("ln(x)^5/x", "oo"),
    ("x/exp(x)", "oo"),
    ("x^2*exp(-x)", "oo"),
    ("exp(-x)*x^100", "oo"),
    ("exp(x + 1)/exp(x)", "oo"),
    ("(1 + 1/x)^x", "oo"),
    ("(1 + 2/x)^x", "oo"),
    ("(1 + 1/x^2)^x", "oo"),
    ("(1 + 1/x)^(x^2)", "oo"),
    ("(1 + 1/x)^x", "-oo"),
    ("(1 - 1/x)^x", "oo"),
    ("x^(1/x)", "oo"),
    ("(2*x)^(1/x)", "oo"),
    ("x^(2/x)", "oo"),
    ("(ln(x))^(1/x)", "oo"),
    ("x^ln(x)/exp(x)", "oo"),
    ("(1 + 1/x)^(x^2)", "-oo"),
    ("(1 + 3*x)^(1/x)", "0"),
    # roots and powers
    ("sqrt(x + 1) - sqrt(x)", "oo"),
    ("x - sqrt(x^2 + 1)", "oo"),
    ("x - sqrt(x^2 + x)", "oo"),
    ("sqrt(x^2 + x) - x", "oo"),
    ("sqrt(x^2 + 1) - sqrt(x^2 - 1)", "oo"),
    ("x^(1/2)/(x + 1)^(1/2)", "oo"),
    ("(x^2 + 1)^(1/2) - x", "oo"),
    ("(x^3 + x)^(1/3) - x", "oo"),
    ("x*((1 + 1/x)^(1/2) - 1)", "oo"),
    ("(1 + 1/x^2)^x", "oo"),
    ("(1 + 1/x)^(x^2)", "-oo"),
    ("(1/x)^(1/ln(x))", "0"),
    ("x^(1/ln(x))", "0"),
    ("(x^(3/2) + x)/(x^(3/2) - x)", "oo"),
    # trig near zero
    ("sin(x)/x^2", "0+"),
    ("sin(x^2)/x", "0"),
    ("(1 - cos(2*x))/x^2", "0"),
    ("(1 - cos(x))/(x*sin(x))", "0"),
    ("sin(x)/tan(x)", "0"),
    ("(sin(x) - tan(x))/x^3", "0"),
    ("(1 - cos(x))/x^4", "0"),
    ("sin(2*x)/x", "0"),
    ("sec(x) - tan(x)", "pi/2-"),
    # oscillatory / no limit
    ("sin(x)", "oo"),
    ("cos(x)", "oo"),
    ("sin(x)/x", "-oo"),
    ("x*sin(1/x)", "oo"),
    ("x^2*sin(1/x)", "oo"),
    ("x*sin(x)", "oo"),
    ("exp(x)*sin(x)", "oo"),
    ("sin(x) + cos(x)", "oo"),
    # one-sided and finite points
    ("1/x", "0+"),
    ("1/x", "0-"),
    ("1/x^2", "0"),
    ("ln(x)", "0+"),
    ("exp(1/x)", "0-"),
    ("x*ln(x)", "0+"),
    ("tan(x)", "pi/2-"),
    ("1/(1 - exp(x))", "0+"),
    ("sqrt(x)", "0"),
    ("(1 + x)^(1/x)", "0+"),
    ("x^x", "0+"),
    ("abs(x)/x", "0+"),
    ("abs(x)/x", "0-"),
    # second batch: algebraic growth, logarithms, expansions
    ("x^2/exp(x)", "oo"),
    ("(x^2 - 4)/(x - 2)", "-oo"),
    ("(x^5 + x)/(x^6 + 1)", "0"),
    ("(2*x + 1)/(x^2 + 3)", "0"),
    ("(x^2 + 1)/(x + 1)", "-oo"),
    # inverse trig, hyperbolic and error functions at infinity
    ("atan(x)", "oo"),
    ("atan(x)", "-oo"),
    ("atan(x)/x", "oo"),
    ("atan(2*x) - pi/2", "oo"),
    ("atan(x) - pi/4", "1"),
    ("atan(3*x + 1)", "-oo"),
    ("tanh(x)", "oo"),
    ("tanh(x)", "-oo"),
    ("tanh(2*x)", "oo"),
    ("x*tanh(x)", "oo"),
    ("tanh(x) - 1", "oo"),
    ("erf(x)", "oo"),
    ("erf(x)", "-oo"),
    ("erf(x)/x", "oo"),
    ("ln(x) - ln(x + 1)", "oo"),
    ("ln(x) - ln(2*x)", "oo"),
    ("ln(x + 1) - ln(x)", "oo"),
    ("asin(x)", "1-"),
    ("acos(x)", "-1+"),
]

# SymPy 1.14 reports oo here; the true limit is 0 because the base stays below
# one while the exponent grows without bound.
MANUAL = {("(1 + 1/x)^(x^2)", "-oo"): 0}

POINT_TO_SYMPY = {
    "oo": sp.oo,
    "-oo": -sp.oo,
    "0": 0,
    "0+": 0,
    "0-": 0,
    "pi/2-": sp.pi / 2,
    "1-": sp.Integer(1),
    "-1+": sp.Integer(-1),
}


def sympy_expr(text):
    return sp.sympify(text, locals={"ln": sp.log, "abs": sp.Abs})


def oracle(expr, point):
    if (expr, point) in MANUAL:
        return ("value", sp.Integer(MANUAL[(expr, point)]))
    x = sp.Symbol("x")
    e = sympy_expr(expr)
    try:
        if point.endswith("+"):
            val = sp.limit(e, x, POINT_TO_SYMPY[point], "+")
        elif point.endswith("-"):
            val = sp.limit(e, x, POINT_TO_SYMPY[point], "-")
        else:
            val = sp.limit(e, x, POINT_TO_SYMPY[point])
    except Exception as exc:
        return ("skip", str(exc))
    if val is sp.nan or val.has(sp.AccumBounds):
        return ("dne", None)
    if val is sp.oo:
        return ("inf", None)
    if val is -sp.oo:
        return ("ninf", None)
    return ("value", val)


def to_sympy(text):
    text = text.replace("-inf", "-oo").replace("inf", "oo")
    text = re.sub(r"(?<![A-Za-z_])e(?![A-Za-z_])", "E", text)
    return sp.sympify(text, locals={"ln": sp.log, "abs": sp.Abs, "E": sp.E})


def run_kernel(query, specs):
    proc = subprocess.run([query, *specs], capture_output=True, text=True,
                          timeout=1800)
    lines = [line for line in proc.stdout.splitlines() if line.startswith("{")]
    return [json.loads(line) for line in lines]


def main():
    root = Path(__file__).resolve().parents[3]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--query", default=str(root / "core/build/calc_kernel/calc_kernel_query"))
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()

    specs, meta = [], []
    for expr, point in CASES:
        kernel_point = "inf" if point == "oo" else "-inf" if point == "-oo" else point
        specs.append(f"lim({expr}, x->{kernel_point})")
        meta.append((expr, point))

    results = run_kernel(args.query, specs)
    if len(results) != len(specs):
        print(f"query tool returned {len(results)} of {len(specs)} results")
        return 1

    passed = failed = skipped = 0
    failures = []
    for (expr, point), res in zip(meta, results):
        kind, expected = oracle(expr, point)
        if kind == "skip":
            skipped += 1
            continue
        got = res.get("result_expr", "")
        closed = res.get("closed_form", False)
        diag = res.get("diagnostic_code", "")
        ok = False
        note = ""
        if not closed:
            ok = kind == "dne" and diag != ""
            note = f"no closed form ({diag})"
        elif kind == "dne":
            note = f"expected DNE, got {got}"
        elif kind == "inf":
            ok = got == "inf"
        elif kind == "ninf":
            ok = got == "-inf"
        else:
            try:
                diff = sp.simplify(to_sympy(got) - expected)
                ok = diff == 0
                if not ok:
                    try:
                        ok = abs(complex(sp.N(diff, 30))) < sp.Float("1e-12")
                    except Exception:
                        ok = False
            except Exception as exc:
                note = f"compare error {exc}"
        if ok:
            passed += 1
        else:
            failed += 1
            failures.append((expr, point, got, kind, expected, diag, note))

    total = passed + failed
    print(f"limits corpus: {passed}/{total} passed ({skipped} skipped)")
    for expr, point, got, kind, expected, diag, note in failures:
        print(f"FAIL {expr} @ {point} -> {got!r} | expected {kind} {expected} | "
              f"{diag} {note}")
    accuracy = 100.0 * passed / total if total else 0.0
    print(f"accuracy: {accuracy:.1f}%")
    if args.verbose:
        print(f"cases: {len(CASES)}")
    return 0 if accuracy >= 95.0 else 1


if __name__ == "__main__":
    sys.exit(main())

"""Property-based audit of the calculus workbenches.

Every feature is exercised with random expressions from a small grammar and
checked against SymPy or a defining identity, never against the engine's own
text.  An antiderivative is verified by differentiating it, a Taylor polynomial
by comparing its coefficients, a Wronskian by rebuilding the determinant.

Usage:
    python3 python/bughunt/calculus_hunt.py --cases 1000
    python3 python/bughunt/calculus_hunt.py --only derivative,integral --cases 50

The script writes reports/calculus_hunt.json and prints a per-feature table.
It exits non-zero when any check fails.
"""

from __future__ import annotations

import argparse
import json
import math
import pathlib
import random
import re
import signal
import sys
import time
from dataclasses import dataclass

import mpmath
import sympy

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from harness import Case, Engine, run  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "reports" / "calculus_hunt.json"

X = sympy.Symbol("x")
Y = sympy.Symbol("y")
N = sympy.Symbol("n")


class _Timeout(Exception):
    pass


class _RangeLimit(Exception):
    """An exact answer that does not fit int64, not a wrong answer."""

    def __init__(self, request: dict):
        super().__init__("integer_overflow")
        self.request = request


def _alarm(signum, frame):  # noqa: ARG001
    raise _Timeout()


# ------------------------------------------------------------------ parsing
def _expr(text: str) -> sympy.Expr:
    text = text.strip().replace("−", "-").replace("·", "*")
    text = text.replace("^", "**")
    text = text.replace("ln(", "log(")
    text = text.replace("abs(", "Abs(")
    # The engine prints Euler's number as a bare `e` and the imaginary unit as
    # a bare `i`; SymPy spells them E and I.
    text = re.sub(r"(?<![A-Za-z])e(?![A-Za-z])", "E", text)
    text = re.sub(r"(?<![A-Za-z])i(?![A-Za-z])", "I", text)
    text = re.sub(r"(\d)I", r"\1*I", text)
    return sympy.sympify(text)


# Per-case deadline.  ASan makes every allocation several times more expensive,
# so a sanitizer run sets this higher with --limit.
LIMIT = 20.0


def _solve(engine: Engine, request: dict, limit: float | None = None) -> dict:
    outcome = run(engine, Case(name="", module="", request=request),
                  limit=LIMIT if limit is None else limit)
    if outcome.status == "timeout":
        raise AssertionError(f"timeout: {request}")
    return outcome.response


# ------------------------------------------------------------------ grammar
# Expressions are tuples so the same tree renders to engine text and to SymPy.
def _engine(node) -> str:
    kind = node[0]
    if kind == "x":
        return "x"
    if kind == "y":
        return "y"
    if kind == "num":
        value = node[1]
        if isinstance(value, sympy.Rational) and value.q != 1:
            return f"({value.p}/{value.q})"
        return str(int(value))
    if kind == "add":
        return f"({_engine(node[1])} + {_engine(node[2])})"
    if kind == "sub":
        return f"({_engine(node[1])} - {_engine(node[2])})"
    if kind == "mul":
        return f"({_engine(node[1])}*{_engine(node[2])})"
    if kind == "div":
        return f"({_engine(node[1])})/({_engine(node[2])})"
    if kind == "pow":
        return f"({_engine(node[1])})^{node[2]}"
    if kind == "fn":
        name, arg = node[1], node[2]
        if name == "ln":
            return f"ln({_engine(arg)})"
        if name == "sqrt":
            return f"sqrt({_engine(arg)})"
        return f"{name}({_engine(arg)})"
    raise AssertionError(f"bad node {node!r}")


def _sympy(node) -> sympy.Expr:
    kind = node[0]
    if kind == "x":
        return X
    if kind == "y":
        return Y
    if kind == "num":
        return sympy.sympify(node[1])
    if kind == "add":
        return _sympy(node[1]) + _sympy(node[2])
    if kind == "sub":
        return _sympy(node[1]) - _sympy(node[2])
    if kind == "mul":
        return _sympy(node[1]) * _sympy(node[2])
    if kind == "div":
        return _sympy(node[1]) / _sympy(node[2])
    if kind == "pow":
        return _sympy(node[1]) ** node[2]
    if kind == "fn":
        name, arg = node[1], _sympy(node[2])
        table = {
            "sin": sympy.sin, "cos": sympy.cos, "tan": sympy.tan,
            "exp": sympy.exp, "ln": sympy.log, "sqrt": sympy.sqrt,
            "atan": sympy.atan, "asin": sympy.asin, "acos": sympy.acos,
            "sinh": sympy.sinh, "cosh": sympy.cosh, "tanh": sympy.tanh,
        }
        return table[name](arg)
    raise AssertionError(f"bad node {node!r}")


def _leaf(rng: random.Random):
    return rng.choice([
        ("x",),
        ("num", rng.randint(-4, 4)),
        ("num", sympy.Rational(rng.randint(1, 4), rng.randint(1, 4))),
    ])


def _safe_denominator(rng: random.Random, depth: int):
    # A square plus a positive constant never vanishes on the real line.
    return ("add", ("pow", _gen(rng, depth, "any"), 2), ("num", rng.randint(1, 3)))


def _gen(rng: random.Random, depth: int, kind: str = "any"):
    if depth <= 0:
        return _leaf(rng)
    r = rng.random()
    if r < 0.28:
        return ("add", _gen(rng, depth - 1), _gen(rng, depth - 1))
    if r < 0.52:
        return ("mul", _gen(rng, depth - 1), _gen(rng, depth - 1))
    if r < 0.64:
        return ("div", _gen(rng, depth - 1), _safe_denominator(rng, depth - 1))
    if r < 0.76:
        return ("pow", _gen(rng, depth - 1), rng.choice([2, 3]))
    name = rng.choice(["sin", "cos", "tan", "exp", "ln", "sqrt", "atan",
                       "sinh", "cosh", "tanh", "asin", "acos"])
    arg = _gen(rng, depth - 1)
    if name == "ln":
        arg = ("add", ("pow", arg, 2), ("num", 1))
    elif name == "sqrt":
        arg = ("add", ("pow", arg, 2), ("num", 1))
    elif name in ("asin", "acos"):
        arg = ("fn", "sin", arg)
    return ("fn", name, arg)


POINTS = [sympy.Rational(1, 2), sympy.Rational(-1, 3), sympy.Rational(7, 5),
          sympy.Rational(-9, 4), sympy.Rational(2, 7), sympy.Rational(11, 6),
          sympy.Rational(1, 10), sympy.Rational(-2), sympy.Rational(3),
          sympy.Rational(-7, 3)]


def _eval(expr: sympy.Expr, point) -> float | None:
    try:
        value = complex(sympy.N(expr.subs(X, point), 30))
    except Exception:  # noqa: BLE001 - undefined value at this point
        return None
    if not (math.isfinite(value.real) and math.isfinite(value.imag)):
        return None
    if abs(value.imag) > 1e-9 * max(1.0, abs(value.real)):
        return None
    if abs(value.real) > 1e12:
        return None
    return value.real


def _same(a: sympy.Expr, b: sympy.Expr, tol: float = 1e-7) -> tuple[bool, str]:
    checked = 0
    for point in POINTS:
        va, vb = _eval(a, point), _eval(b, point)
        if va is None or vb is None:
            continue
        checked += 1
        if abs(va - vb) > tol * max(1.0, abs(va), abs(vb)):
            return False, f"x={point}: {va:.12g} vs {vb:.12g}"
    if checked >= 2:
        return True, ""
    # A symbolic fallback only for expressions small enough that simplify is
    # bounded; a huge difference is reported instead of hanging the run.
    diff = sympy.expand(a - b)
    if sympy.count_ops(diff) <= 120:
        try:
            if sympy.simplify(diff) == 0:
                return True, ""
        except Exception:  # noqa: BLE001
            pass
    return False, "no comparable point"


# ------------------------------------------------------------------ checks
def check_derivative(engine: Engine, rng: random.Random) -> None:
    node = _gen(rng, rng.randint(1, 4))
    order = rng.choice([1, 1, 2, 2, 3])
    r = _solve(engine, {"mode": "derivative", "lang": "en",
                        "input": _engine(node), "order": order})
    if not r["ok"] and r.get("error_code") == "integer_overflow":
        # A nested rational coefficient can exceed int64 after expansion even
        # though the derivative exists.  Counted as a documented range limit,
        # never as a pass.
        raise _RangeLimit(engine.last_request)
    assert r["ok"], r.get("error_code")
    got = _expr(r["solution"]["plain"])
    want = sympy.diff(_sympy(node), X, order)
    ok, why = _same(got, want)
    assert ok, f"d^{order} differs ({why})"


def _drop_abs_in_logs(expr: sympy.Expr) -> sympy.Expr:
    return expr.replace(
        lambda e: isinstance(e, sympy.log) and e.args and e.args[0].has(sympy.Abs),
        lambda e: sympy.log(e.args[0].replace(sympy.Abs, lambda a: a)))


def check_integral(engine: Engine, rng: random.Random) -> None:
    node = _integrand(rng)
    integrand = _sympy(node)
    r = _solve(engine, {"mode": "integral", "lang": "en",
                        "input": _engine(node)})
    assert r["ok"], r.get("error_code")
    text = r["solution"]["plain"]
    got = _drop_abs_in_logs(_expr(text))
    # The defining identity: differentiating the answer gives the integrand.
    # `ln(abs(u))` and `ln(u)` have the same derivative where u > 0, and SymPy
    # differentiates Abs into sign(), which is not the integrand on u < 0.
    ok, why = _same(sympy.diff(got, X), integrand)
    assert ok, f"antiderivative does not differentiate back ({why})"
    if "Integral(" in text:
        assert r.get("closed_form") is False, \
            "an unevaluated integral is marked closed_form"


def _integrand(rng: random.Random):
    kind = rng.randint(0, 8)
    a = rng.choice([1, 2, 3, -1, -2])
    b = rng.choice([1, 2, 3, -1])
    n = rng.randint(0, 4)
    if kind == 0:
        return ("pow", ("x",), n)
    if kind == 1:
        return ("mul", ("pow", ("x",), n),
                ("fn", "exp", ("mul", ("num", a), ("x",))))
    if kind == 2:
        return ("fn", "sin", ("add", ("mul", ("num", a), ("x",)),
                              ("num", b)))
    if kind == 3:
        return ("div", ("num", 1), ("add", ("pow", ("x",), 2),
                                    ("num", a * a)))
    if kind == 4:
        return ("div", ("num", 1), ("add", ("x",), ("num", -a)))
    if kind == 5:
        return ("mul", ("fn", "ln", ("x",)), ("pow", ("x",), n))
    if kind == 6:
        if rng.random() < 0.5:
            return ("pow", ("fn", "sin", ("x",)), 2)
        return ("pow", ("fn", "cos", ("x",)), 3)
    if kind == 7:
        return ("mul", ("fn", "exp", ("mul", ("num", a), ("x",))),
                ("fn", "sin", ("mul", ("num", b), ("x",))))
    return ("div", ("fn", "ln", ("x",)), ("x",))


def check_wronskian(engine: Engine, rng: random.Random) -> None:
    pool = [("num", 1), ("x",), ("pow", ("x",), 2), ("pow", ("x",), 3),
            ("fn", "exp", ("x",)), ("fn", "exp", ("mul", ("num", -1), ("x",))),
            ("fn", "sin", ("x",)), ("fn", "cos", ("x",)),
            ("mul", ("x",), ("fn", "exp", ("x",)))]
    count = rng.randint(2, 5)
    nodes = rng.sample(pool, count)
    functions = [_sympy(node) for node in nodes]
    r = _solve(engine, {"mode": "wronskian", "lang": "en",
                        "functions": [_engine(node) for node in nodes]})
    assert r["ok"], r.get("error_code")
    got = _expr(r["solution"]["plain"])
    matrix = sympy.Matrix([[f.diff(X, k) for f in functions]
                           for k in range(count)])
    want = sympy.expand(matrix.det())
    ok, why = _same(got, want, 1e-6)
    assert ok, f"Wronskian differs ({why})"
    # Distinct families are independent: the determinant is not identically 0.
    if sympy.simplify(want) != 0:
        assert r.get("independent") is True, "independent set marked dependent"


def check_limit(engine: Engine, rng: random.Random) -> None:
    node, point, side = _limit_case(rng)
    r = _solve(engine, {"mode": "limit", "lang": "en",
                        "input": _engine(node), "point": point,
                        "side": side})
    assert r["ok"], r.get("error_code")
    got = _expr(r["solution"]["plain"])
    direction = {"both": "+-", "right": "+", "left": "-"}[side]
    want = sympy.limit(_sympy(node), X, sympy.sympify(point), dir=direction)
    ok, why = _same(got, want)
    assert ok, f"limit differs ({why})"


def _limit_case(rng: random.Random):
    cases = [
        (("div", ("fn", "sin", ("x",)), ("x",)), "0", "both"),
        (("div", ("sub", ("num", 1), ("fn", "cos", ("x",))),
          ("pow", ("x",), 2)), "0", "both"),
        (("div", ("sub", ("fn", "exp", ("x",)), ("num", 1)), ("x",)),
         "0", "both"),
        (("div", ("fn", "ln", ("add", ("x",), ("num", 1))), ("x",)),
         "0", "both"),
        (("div", ("sub", ("pow", ("x",), 2), ("num", 1)),
          ("sub", ("x",), ("num", 1))), "1", "both"),
        (("div", ("fn", "tan", ("x",)), ("x",)), "0", "both"),
        (("div", ("sub", ("fn", "exp", ("x",)), ("num", 1)),
          ("fn", "sin", ("x",))), "0", "both"),
        (("mul", ("x",), ("fn", "ln", ("x",))), "0", "right"),
    ]
    return rng.choice(cases)


def check_taylor(engine: Engine, rng: random.Random) -> None:
    node, a, order = _taylor_case(rng)
    r = _solve(engine, {"mode": "taylor", "lang": "en",
                        "input": _engine(node), "a": a, "order": order})
    assert r["ok"], r.get("error_code")
    got = _expr(r["solution"]["plain"])
    want = sympy.series(_sympy(node), X, a, order + 1).removeO()
    want = sympy.expand(want)
    ok, why = _same(got, want)
    assert ok, f"Taylor polynomial differs ({why})"
    remainder = r.get("remainder")
    if remainder is not None:
        text = remainder.get("plain", "") if isinstance(remainder, dict) else str(remainder)
        assert "xi" in text, "the Lagrange remainder does not name its point"


def _taylor_case(rng: random.Random):
    cases = [
        (("fn", "exp", ("x",)), 0), (("fn", "sin", ("x",)), 0),
        (("fn", "cos", ("x",)), 0), (("fn", "ln", ("add", ("x",), ("num", 1))), 0),
        (("div", ("num", 1), ("sub", ("num", 1), ("x",))), 0),
        (("fn", "sqrt", ("add", ("x",), ("num", 1))), 0),
        (("fn", "atan", ("x",)), 0),
    ]
    node, a = rng.choice(cases)
    return node, a, rng.randint(2, 6)


# ------------------------------------------------------------------ helpers
def _poly(rng: random.Random, degree: int, lo: int = -3, hi: int = 3):
    node = ("num", rng.randint(lo, hi))
    for k in range(1, degree + 1):
        c = rng.randint(lo, hi)
        if c:
            node = ("add", node, ("mul", ("num", c), ("pow", ("x",), k)))
    return node


def _poly2(rng: random.Random, degree: int, lo: int = -2, hi: int = 2):
    terms = [("num", rng.randint(lo, hi))]
    for i in range(degree + 1):
        for j in range(degree + 1 - i):
            if i + j == 0 or i + j > degree:
                continue
            c = rng.randint(lo, hi)
            if c == 0:
                continue
            node = ("num", abs(c))
            for _ in range(i):
                node = ("mul", node, ("x",))
            for _ in range(j):
                node = ("mul", node, ("y",))
            terms.append(node if c > 0 else ("mul", ("num", -1), node))
    out = terms[0]
    for term in terms[1:]:
        out = ("add", out, term)
    return out


def _field(response: dict, key: str):
    value = response.get(key)
    if isinstance(value, dict) and value.get("plain"):
        return _expr(value["plain"])
    return None


def _close(a, b, tol: float = 1e-6) -> bool:
    a, b = float(a), float(b)
    return abs(a - b) <= tol * max(1.0, abs(a), abs(b))


# ------------------------------------------------------------------ applications
def check_integral_apps(engine: Engine, rng: random.Random) -> None:
    kind = rng.choice(["area", "area", "volume", "arc_length"])
    a = rng.randint(-2, 0)
    b = a + rng.randint(1, 3)
    if kind == "area":
        g = _poly(rng, rng.randint(0, 2))
        # f - g = (x-a)(b-x) + 1 stays positive on [a, b], so there is no
        # crossing to split and the area is a single integral.
        h = ("add", ("mul", ("add", ("x",), ("num", -a)),
                     ("add", ("num", b), ("mul", ("num", -1), ("x",)))),
             ("num", 1))
        f = ("add", g, h)
        request = {"mode": "integral_apps", "lang": "en", "kind": "area",
                   "input": _engine(f), "g": _engine(g), "a": a, "b": b}
        want = sympy.integrate(_sympy(f) - _sympy(g), (X, a, b))
        want_value = float(want)
    elif kind == "volume":
        f = ("add", ("pow", ("x",), 2), ("num", rng.randint(1, 3)))
        request = {"mode": "integral_apps", "lang": "en", "kind": "volume",
                   "input": _engine(f), "a": a, "b": b}
        want = sympy.pi * sympy.integrate(_sympy(f) ** 2, (X, a, b))
        want_value = float(want)
    else:
        f = _poly(rng, 2)
        request = {"mode": "integral_apps", "lang": "en", "kind": "arc_length",
                   "input": _engine(f), "a": a, "b": b}
        derivative = sympy.diff(_sympy(f), X)
        integrand = sympy.sqrt(1 + derivative ** 2)
        want = None
        want_value = float(mpmath.quad(sympy.lambdify(X, integrand, "mpmath"),
                                       [a, b]))
    r = _solve(engine, request)
    assert r["ok"], r.get("error_code")
    assert _close(r.get("numeric_value"), want_value, 1e-6), \
        f"{kind}: numeric {r.get('numeric_value')} vs {want_value}"
    if kind == "arc_length":
        assert r.get("type_id") == "arc_length", r.get("type_id")
        return
    assert r.get("type_id") == kind, r.get("type_id")
    got = _field(r, "solution")
    assert got is not None, "no solution"
    ok, why = _same(got, want, 1e-6)
    assert ok, f"{kind} differs ({why})"


def check_partial(engine: Engine, rng: random.Random) -> None:
    f = _poly2(rng, rng.randint(1, 3))
    point = [rng.randint(-2, 2), rng.randint(-2, 2)]
    direction = rng.choice([[1, 0], [0, 1], [1, 1], [2, -1], [-1, 3], [3, 2]])
    r = _solve(engine, {"mode": "partial", "lang": "en", "input": _engine(f),
                        "vars": ["x", "y"], "point": point,
                        "direction": direction})
    assert r["ok"], r.get("error_code")
    fs = _sympy(f)
    got = _field(r, "derivative")
    assert got is not None, "no partial derivative"
    ok, why = _same(got, sympy.diff(fs, X), 1e-9)
    assert ok, f"d/dx differs ({why})"
    got2 = _field(r, "second_derivative")
    assert got2 is not None, "no second partial derivative"
    ok, why = _same(got2, sympy.diff(fs, X, 2), 1e-9)
    assert ok, f"d^2/dx^2 differs ({why})"
    value = _field(r, "function_value")
    assert value is not None, "no function value"
    assert _close(_expr_value(value),
                  fs.subs({X: point[0], Y: point[1]}), 1e-9), "f(point) differs"
    gradient = [sympy.diff(fs, v).subs({X: point[0], Y: point[1]})
                for v in (X, Y)]
    norm = sympy.sqrt(sum(d * d for d in direction))
    want_dir = sum(g * d for g, d in zip(gradient, direction)) / norm
    assert _close(r.get("numeric_value"), want_dir, 1e-7), \
        f"directional derivative {r.get('numeric_value')} vs {want_dir}"


def _expr_value(expr) -> float:
    return float(sympy.N(expr))


def check_series(engine: Engine, rng: random.Random) -> None:
    # (term, verdict, start, tolerance for the partial sum).  The logarithmic
    # cases start at 2 because ln(1) = 0.
    cases = [
        ("1/n^2", "converges", 1, 2e-2),
        ("1/n", "diverges", 1, 0),
        ("1/2^n", "converges", 1, 2e-2),
        ("1/n^3", "converges", 1, 2e-2),
        ("n/(n+1)", "diverges", 1, 0),
        ("3^n", "diverges", 1, 0),
        ("1/n^(3/2)", "converges", 1, 2e-1),
        ("(-1)^n/n", "converges", 1, 2e-2),
        ("1/(n*ln(n)^2)", "converges", 2, 2e-2),
        ("1/(n*ln(n))", "diverges", 2, 0),
    ]
    text, verdict, start, tolerance = rng.choice(cases)
    r = _solve(engine, {"mode": "series", "lang": "en", "input": text,
                        "n": "n", "start": start})
    assert r["ok"], r.get("error_code")
    assert r.get("series_verdict") == verdict, \
        f"{text}: {r.get('series_verdict')} (test {r.get('series_test')})"
    assert r.get("series_test"), "no convergence test named"
    if verdict == "diverges":
        return
    total = sympy.summation(sympy.sympify(text.replace("^", "**")), (N, start, sympy.oo))
    if total.is_number and not total.has(sympy.zoo, sympy.nan, sympy.oo):
        assert _close(r.get("partial_sum"), float(sympy.N(total)), tolerance), \
            f"partial sum {r.get('partial_sum')} vs {float(sympy.N(total))}"
        got = _field(r, "series_sum")
        if got is not None:
            ok, why = _same(got, total, 1e-6)
            assert ok, f"closed sum differs ({why})"


def check_optimize(engine: Engine, rng: random.Random) -> None:
    a, b = -4, 4
    f = _poly(rng, 3)
    r = _solve(engine, {"mode": "optimize", "lang": "en", "input": _engine(f),
                        "xmin": a, "xmax": b})
    assert r["ok"], r.get("error_code")
    fs = _sympy(f)
    sample = sympy.lambdify(X, fs, "math")
    grid = [a + (b - a) * k / 4000 for k in range(4001)]
    values = [sample(g) for g in grid]
    for root in sympy.solve(sympy.diff(fs, X), X):
        if root.is_real and a <= float(root) <= b:
            values.append(float(fs.subs(X, root)))
    want_max, want_min = max(values), min(values)
    got_max = _field(r, "maximum")
    got_min = _field(r, "minimum")
    assert got_max is not None and got_min is not None, "missing extremum"
    assert _close(_expr_value(got_max), want_max, 1e-5), \
        f"maximum {_expr_value(got_max)} vs {want_max}"
    assert _close(_expr_value(got_min), want_min, 1e-5), \
        f"minimum {_expr_value(got_min)} vs {want_min}"
    for key, value in (("maximum_at", got_max), ("minimum_at", got_min)):
        at = _field(r, key)
        assert at is not None, f"missing {key}"
        assert _close(fs.subs(X, _expr_value(at)), _expr_value(value), 1e-5), \
            f"{key} does not evaluate to the reported extremum"


def check_behaviour(engine: Engine, rng: random.Random) -> None:
    a, b = -5, 5
    f = _poly(rng, 3, -4, 4)
    r = _solve(engine, {"mode": "behaviour", "lang": "en", "input": _engine(f),
                        "xmin": a, "xmax": b})
    assert r["ok"], r.get("error_code")
    fs = _sympy(f)
    df = sympy.diff(fs, X)
    d2f = sympy.diff(fs, X, 2)
    critical = r.get("critical") or []
    roots = [float(c) for c in sympy.solve(df, X)
             if c.is_real and a < float(c) < b]
    assert len(critical) == len(roots), \
        f"{len(critical)} critical points reported, {len(roots)} real roots"
    for entry in critical:
        x = _expr_value(_field(entry, "x"))
        # The printed coordinate has six significant digits, so the residual
        # is bounded by |f''| times the printing error.
        assert abs(float(df.subs(X, x))) < 1e-3, f"critical point x={x} is not a root"
        second = float(d2f.subs(X, x))
        kind = entry.get("kind")
        if kind == "maximum":
            assert second < 1e-9, f"maximum at {x} has f'' = {second}"
        elif kind == "minimum":
            assert second > -1e-9, f"minimum at {x} has f'' = {second}"
        elif kind == "inflection":
            # A stationary point of inflection (x^3 at 0): f' = 0 but the sign
            # of f' does not change.  Both sides must keep the same sign.
            left = float(df.subs(X, x - 0.01))
            right = float(df.subs(X, x + 0.01))
            assert left * right > 0 or abs(left - right) < 1e-12, \
                f"flat point at {x} is not stationary ({left}, {right})"
            assert abs(second) < 1e-2, f"flat point at {x} has f'' = {second}"
        else:
            raise AssertionError(f"unexpected critical kind {kind!r}")
    inflections = [ _expr_value(_field(e, "x")) for e in (r.get("inflections") or []) ]
    for x in inflections:
        assert abs(float(d2f.subs(X, x))) < 1e-3, f"inflection x={x} has f'' != 0"
    pieces = r.get("pieces") or []
    assert pieces, "no monotonicity intervals"
    for piece in pieces:
        lo, hi = piece["lo"], piece["hi"]
        mid = (lo + hi) / 2
        exact = sympy.Rational(mid).limit_denominator(10**6)
        sign = float(sympy.sign(df.subs(X, exact)))
        if piece["sign"] > 0:
            assert sign > 0, f"interval [{lo},{hi}] claims increasing, f'(mid) = {sign}"
            assert piece["trend"] == "increasing"
        elif piece["sign"] < 0:
            assert sign < 0, f"interval [{lo},{hi}] claims decreasing, f'(mid) = {sign}"
            assert piece["trend"] == "decreasing"
        else:
            # A constant piece must really have f' = 0 throughout, not just at
            # the midpoint.
            assert sympy.simplify(df) == 0, f"interval [{lo},{hi}] claims constant but f' = {df}"
            assert piece["trend"] == "constant", piece["trend"]


def check_tangent(engine: Engine, rng: random.Random) -> None:
    f = _poly(rng, rng.randint(1, 3))
    at = rng.choice([-2, -1, 0, 1, 2])
    r = _solve(engine, {"mode": "tangent", "lang": "en", "input": _engine(f),
                        "at": str(at)})
    assert r["ok"], r.get("error_code")
    fs = _sympy(f)
    slope = _field(r, "slope")
    assert slope is not None, "no tangent slope"
    want = sympy.diff(fs, X).subs(X, at)
    assert _close(_expr_value(slope), want, 1e-9), \
        f"slope {_expr_value(slope)} vs {want}"
    normal = _field(r, "normal_slope")
    if want != 0:
        assert normal is not None, "no normal slope"
        assert _close(_expr_value(normal) * float(want), -1, 1e-9), \
            "normal slope is not the negative reciprocal"


def check_mvt(engine: Engine, rng: random.Random) -> None:
    a = rng.randint(-3, 0)
    b = a + rng.randint(1, 4)
    f = _poly(rng, rng.randint(1, 3))
    r = _solve(engine, {"mode": "mvt", "lang": "en", "input": _engine(f),
                        "a": a, "b": b})
    assert r["ok"], r.get("error_code")
    fs = _sympy(f)
    secant = (fs.subs(X, b) - fs.subs(X, a)) / (b - a)
    points = r.get("points") or []
    assert points, "no mean-value point"
    for point in points:
        text = point["plain"] if isinstance(point, dict) else str(point)
        c = _expr_value(_expr(text))
        assert a < c < b, f"point {c} outside ({a}, {b})"
        # The reported point carries six significant digits.
        assert _close(sympy.diff(fs, X).subs(X, c), secant, 1e-4), \
            f"f'({c}) does not equal the secant slope"


def check_continuity(engine: Engine, rng: random.Random) -> None:
    a = rng.choice([-2, -1, 1, 2])
    cases = [
        (f"1/(x - {a})", str(a), "infinite"),
        (f"1/(x - {a})^2", str(a), "infinite"),
        (f"(x^2 - {a*a})/(x - {a})", str(a), "removable"),
        (f"abs(x - {a})/(x - {a})", str(a), "jump"),
    ]
    text, point, kind = rng.choice(cases)
    r = _solve(engine, {"mode": "continuity", "lang": "en", "input": text,
                        "point": point})
    assert r["ok"], r.get("error_code")
    assert r.get("discontinuity") == kind, \
        f"{text}: {r.get('discontinuity')!r} instead of {kind!r}"
    if kind == "removable":
        left = _field(r, "left_value")
        right = _field(r, "right_value")
        assert left is not None and right is not None
        assert _close(_expr_value(left), _expr_value(right), 1e-9), \
            "removable discontinuity has unequal one-sided limits"
    if kind == "jump":
        left = _field(r, "left_value")
        right = _field(r, "right_value")
        assert left is not None and right is not None
        assert not _close(_expr_value(left), _expr_value(right), 1e-9), \
            "jump discontinuity has equal one-sided limits"


def check_lhopital(engine: Engine, rng: random.Random) -> None:
    cases = [
        ("sin(x)", "x", "0"),
        ("exp(x) - 1", "x", "0"),
        ("1 - cos(x)", "x^2", "0"),
        ("ln(1 + x)", "x", "0"),
        ("x^2 - 1", "x - 1", "1"),
        ("tan(x) - x", "x^3", "0"),
        ("x - sin(x)", "x^3", "0"),
    ]
    f, g, point = rng.choice(cases)
    r = _solve(engine, {"mode": "lhopital", "lang": "en", "input": f, "g": g,
                        "point": point})
    assert r["ok"], r.get("error_code")
    got = _field(r, "solution")
    assert got is not None, "no limit"
    want = sympy.limit(_expr(f) / _expr(g), X, sympy.sympify(point))
    ok, why = _same(got, want, 1e-7)
    assert ok, f"L'Hopital limit differs ({why})"


def check_envelope(engine: Engine, rng: random.Random) -> None:
    cases = [
        ("y = c*x + c^2", "y + x^2/4"),
        ("y = c*x - c^2", "y - x^2/4"),
        ("y = c*x + 1/c", "y^2 - 4*x"),
        ("y = c*x + 1/c^2", "4*y^3 - 27*x^2"),
        ("x^2 + y^2 = c^2", None),
    ]
    family, expected = rng.choice(cases)
    r = _solve(engine, {"mode": "envelope", "lang": "en", "input": family})
    assert r["ok"], r.get("error_code")
    curves = r.get("envelope") or []
    if expected is None:
        assert curves == [], f"{family} has no envelope, got {curves}"
        return
    assert curves, f"{family} has an envelope, got none"
    want = _expr(expected)
    for curve in curves:
        got = _expr(curve["plain"])
        # The reported equation is proportional to the expected one; both are
        # implicit, so the ratio at several generic points must be constant.
        ratios = []
        for px, py in ((1, 2), (2, 1), (3, 5), (-1, 2), (2, -3)):
            gv = _eval(got.subs(Y, py), px)
            wv = _eval(want.subs(Y, py), px)
            if gv is None or wv is None or abs(wv) < 1e-9:
                continue
            ratios.append(gv / wv)
        assert len(ratios) >= 2, f"{family}: not comparable at enough points"
        assert max(ratios) - min(ratios) < 1e-6 * max(1.0, max(abs(r) for r in ratios)), \
            f"{family}: envelope {got} is not proportional to {want}"


def check_orthogonal(engine: Engine, rng: random.Random) -> None:
    # (family, slope of the family).  The orthogonal slope must be the
    # negative reciprocal of this one.
    cases = [
        ("y = c*x", Y / X),
        ("x^2 + y^2 = c^2", -X / Y),
        ("y = c*x^2", 2 * Y / X),
    ]
    family, family_slope = rng.choice(cases)
    r = _solve(engine, {"mode": "orthogonal", "lang": "en", "input": family})
    assert r["ok"], r.get("error_code")
    slope = _field(r, "trajectory_slope")
    assert slope is not None, f"{family}: no trajectory slope"
    gap = sympy.simplify(slope * family_slope + 1)
    assert gap == 0, f"{family}: slopes do not multiply to -1 ({slope})"


def check_integral_nonelementary(engine: Engine, rng: random.Random) -> None:
    cases = ["sin(x^2)", "cos(x^2)", "sqrt(1 + x^3)", "1/ln(x)"]
    text = rng.choice(cases)
    r = _solve(engine, {"mode": "integral", "lang": "en", "input": text})
    assert r["ok"], r.get("error_code")
    plain = r["solution"]["plain"]
    if "Integral(" in plain:
        assert r.get("closed_form") is False, \
            f"{text}: unevaluated integral marked closed_form"


FEATURES = {
    "derivative": check_derivative,
    "integral": check_integral,
    "wronskian": check_wronskian,
    "limit": check_limit,
    "taylor": check_taylor,
    "integral_apps": check_integral_apps,
    "partial": check_partial,
    "series": check_series,
    "optimize": check_optimize,
    "behaviour": check_behaviour,
    "tangent": check_tangent,
    "mvt": check_mvt,
    "continuity": check_continuity,
    "lhopital": check_lhopital,
    "envelope": check_envelope,
    "orthogonal": check_orthogonal,
    "integral_nonelementary": check_integral_nonelementary,
}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", type=int, default=1000)
    ap.add_argument("--only", default="")
    ap.add_argument("--lib", default="")
    ap.add_argument("--seed", type=int, default=20261129)
    ap.add_argument("--json", default=str(REPORT))
    ap.add_argument("--limit", type=float, default=20.0,
                    help="deadline per case in seconds")
    args = ap.parse_args()
    global LIMIT
    LIMIT = args.limit

    engine = Engine(args.lib) if args.lib else Engine()
    names = [n.strip() for n in args.only.split(",") if n.strip()] or list(FEATURES)
    summary: dict[str, dict] = {}
    failures = 0
    started = time.time()
    for name in names:
        rng = random.Random(f"{args.seed}-{name}")
        passed = 0
        limited = 0
        problems: list[str] = []
        began = time.time()
        for _ in range(args.cases):
            old = signal.signal(signal.SIGALRM, _alarm)
            signal.setitimer(signal.ITIMER_REAL, 30.0)
            try:
                FEATURES[name](engine, rng)
                passed += 1
            except _Timeout:
                if len(problems) < 8:
                    problems.append(
                        f"verification timeout | {json.dumps(engine.last_request)}")
            except _RangeLimit as exc:
                limited += 1
                if len(problems) < 8:
                    problems.append(
                        f"range limit (integer_overflow) | {json.dumps(exc.request)}")
            except AssertionError as exc:
                if len(problems) < 8:
                    problems.append(f"{exc} | {json.dumps(engine.last_request)}")
            except Exception as exc:  # noqa: BLE001
                if len(problems) < 8:
                    problems.append(
                        f"{type(exc).__name__}: {exc} | "
                        f"{json.dumps(engine.last_request)}")
            finally:
                signal.setitimer(signal.ITIMER_REAL, 0)
                signal.signal(signal.SIGALRM, old)
        seconds = time.time() - began
        failures += len(problems)
        summary[name] = {"cases": args.cases, "pass": passed,
                         "range_limited": limited,
                         "seconds": round(seconds, 1),
                         "rate": passed / args.cases if args.cases else 0.0,
                         "problems": problems}
        rate = 100.0 * passed / args.cases if args.cases else 0.0
        suffix = f" ({limited} range-limited)" if limited else ""
        print(f"{name:<24} {passed:>5}/{args.cases:<5} {rate:7.2f}% "
              f"{seconds:7.1f}s{suffix}", flush=True)
        for problem in problems:
            print(f"    ! {problem}", flush=True)

    wall = time.time() - started
    out = pathlib.Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(
        {"seed": args.seed, "cases_per_feature": args.cases,
         "wall_seconds": round(wall, 1), "failures": failures,
         "features": summary}, indent=2))
    print(f"wrote {args.json}")
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())

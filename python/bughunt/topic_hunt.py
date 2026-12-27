"""Property-based audit of the topic workbenches (phase 3).

Every module outside the calculus workbenches is exercised with random inputs
and checked against an independent computation: SymPy transforms and ODE
solutions, mpmath quadrature, a hand-written RK4/AB2, a finite-difference
eigenvalue solve, or a defining identity (a PDE residual must vanish, a Fourier
coefficient must equal its integral, Phi(t) must solve Phi' = A Phi).

Usage:
    python3 python/bughunt/topic_hunt.py --cases 200
    python3 python/bughunt/topic_hunt.py --only laplace,heat --cases 20

The script writes reports/topic_hunt.json and prints a per-feature table.  It
exits non-zero when any check fails.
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

import mpmath
import numpy as np
import sympy

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from harness import Engine  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "reports" / "topic_hunt.json"

T, S = sympy.symbols("t s", real=True)
X, Y = sympy.symbols("x y", real=True)
TAU = sympy.symbols("tau", positive=True)

LOCALS = {"e": sympy.E, "pi": sympy.pi, "i": sympy.I, "E": sympy.E,
          "I": sympy.I, "t": T, "s": S, "x": X, "y": Y}


class _Timeout(Exception):
    pass


def _alarm(signum, frame):  # noqa: ARG001
    raise _Timeout()


# ------------------------------------------------------------------ parsing
def _expr(text: str) -> sympy.Expr:
    s = text.strip()
    s = s.replace("^", "**")
    s = re.sub(r"(?<![A-Za-z_])e(?![A-Za-z_])", "E", s)
    s = re.sub(r"(?<![A-Za-z_])i(?![A-Za-z_])", "I", s)
    s = s.replace("ln(", "log(").replace("abs(", "Abs(")
    return sympy.sympify(s, locals=LOCALS)


def _field(response: dict, key: str):
    value = response.get(key)
    if isinstance(value, dict) and value.get("plain"):
        return _expr(value["plain"])
    return None


def _close(a, b, tol: float = 1e-7) -> bool:
    a, b = complex(sympy.N(a)), complex(sympy.N(b))
    if abs(a - b) <= tol * max(1.0, abs(a), abs(b)):
        return True
    return abs(a - b) <= tol


def _value(expr, subs: dict, default=0.0) -> float:
    try:
        got = expr.subs(subs)
        return float(sympy.N(got))
    except Exception:  # noqa: BLE001
        return default


def _topic(engine: Engine, name: str, **params) -> dict:
    request = {"mode": "topic", "topic": name, "lang": "en"}
    request.update(params)
    engine.last_request = request
    return engine.call(request)


def _assert_checks(response: dict) -> None:
    assert response.get("ok"), response.get("error_code")
    for check in response.get("checks") or []:
        assert check["ok"], (check.get("name_key"), check.get("detail_math"))


# ------------------------------------------------------------------ transforms
def check_laplace(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(0, 4)
    a = rng.choice([-3, -2, -1, 2, 3])
    w = rng.choice([1, 2, 3, 4])
    kind = rng.choice(["poly", "exp", "sin", "cos", "sinh", "cosh", "texp"])
    if kind == "poly":
        text, f = f"t^{n}", T ** n
    elif kind == "exp":
        text, f = f"exp({a}*t)", sympy.exp(a * T)
    elif kind == "sin":
        text, f = f"sin({w}*t)", sympy.sin(w * T)
    elif kind == "cos":
        text, f = f"cos({w}*t)", sympy.cos(w * T)
    elif kind == "sinh":
        text, f = f"sinh({w}*t)", sympy.sinh(w * T)
    elif kind == "cosh":
        text, f = f"cosh({w}*t)", sympy.cosh(w * T)
    else:
        text, f = f"t*exp({a}*t)", T * sympy.exp(a * T)

    r = _topic(engine, "laplace", f=text)
    _assert_checks(r)
    got = _field(r, "solution")
    assert got is not None, "no transform"
    want = sympy.laplace_transform(f, T, S, noconds=True)
    for s0 in (0.7, 1.9):
        assert _close(got.subs(S, s0), want.subs(S, s0), 1e-7), \
            f"L{{{text}}} at s={s0}: {got} vs {want}"


def check_inverse_laplace(engine: Engine, rng: random.Random) -> None:
    a = rng.choice([-2, -1, 1, 2])
    b = rng.choice([-3, -2, 2, 3])
    w = rng.choice([1, 2, 3])
    kind = rng.choice(["sin", "cos", "distinct", "repeated", "shifted_cos",
                       "shifted_sin"])
    if kind == "sin":
        text, F = f"1/(s^2 + {w*w})", 1 / (S ** 2 + w ** 2)
    elif kind == "cos":
        text, F = f"s/(s^2 + {w*w})", S / (S ** 2 + w ** 2)
    elif kind == "distinct":
        text, F = f"1/((s - {a})*(s - {b}))", 1 / ((S - a) * (S - b))
    elif kind == "repeated":
        text, F = f"1/(s - {a})^2", 1 / (S - a) ** 2
    elif kind == "shifted_cos":
        text, F = f"(s + {a})/((s + {a})^2 + {w*w})", (S + a) / ((S + a) ** 2 + w ** 2)
    else:
        text, F = f"{w}/((s - {a})^2 + {w*w})", w / ((S - a) ** 2 + w ** 2)

    r = _topic(engine, "inverse_laplace", F=text)
    _assert_checks(r)
    got = _field(r, "solution")
    assert got is not None, "no inverse transform"
    want = sympy.inverse_laplace_transform(F, S, T)
    t0 = 0.37
    assert _close(got.subs(T, t0), want.subs(T, t0), 1e-6), \
        f"L^-1{{{text}}} at t={t0}: {got} vs {want}"


def check_laplace_ivp(engine: Engine, rng: random.Random) -> None:
    b = rng.choice([0, 1, 2, 3])
    c = rng.choice([1, 2, 4, 5])
    w = rng.choice([1, 2, 3])
    g_kind = rng.choice(["zero", "sin", "exp", "one"])
    if g_kind == "zero":
        g, rhs = "0", 0
    elif g_kind == "sin":
        g, rhs = f"sin({w}*t)", sympy.sin(w * T)
    elif g_kind == "exp":
        g, rhs = "exp(t)", sympy.exp(T)
    else:
        g, rhs = "1", 1
    y0 = rng.randint(-2, 2)
    v0 = rng.randint(-2, 2)

    r = _topic(engine, "laplace_ivp", g=g, a=1, b=b, c=c, y0=y0, v0=v0)
    _assert_checks(r)
    got = _field(r, "solution")
    assert got is not None, "no IVP solution"
    ode = sympy.Eq(sympy.diff(sympy.Function("y")(T), T, 2) +
                   b * sympy.diff(sympy.Function("y")(T), T) +
                   c * sympy.Function("y")(T), rhs)
    want = sympy.dsolve(ode, sympy.Function("y")(T),
                        ics={sympy.Function("y")(0): y0,
                             sympy.diff(sympy.Function("y")(T), T).subs(T, 0): v0})
    for t0 in (0.4, 0.9):
        assert _close(got.subs(T, t0), want.rhs.subs(T, t0), 1e-6), \
            f"IVP y''+{b}y'+{c}y={g} at t={t0}: {got} vs {want.rhs}"


def check_transform_derivatives(engine: Engine, rng: random.Random) -> None:
    kind = rng.choice(["sin", "cos", "poly", "exp"])
    if kind == "sin":
        f, F = "sin(t)", 1 / (S ** 2 + 1)
    elif kind == "cos":
        f, F = "cos(t)", S / (S ** 2 + 1)
    elif kind == "poly":
        f, F = "t^2", 2 / S ** 3
    else:
        f, F = "exp(t)", 1 / (S - 1)
    y0 = rng.randint(-2, 2)
    v0 = rng.randint(-2, 2)

    r = _topic(engine, "transform_derivatives", f=f, y0=y0, v0=v0)
    _assert_checks(r)
    got = _field(r, "solution")
    assert got is not None, "no transform"
    for s0 in (1.3, 2.2):
        want = S ** 2 * F - S * y0 - v0
        assert _close(got.subs(S, s0), want.subs(S, s0), 1e-8), \
            f"L{{y''}} for {f} at s={s0}: {got} vs {want}"


def check_step_functions(engine: Engine, rng: random.Random) -> None:
    shift = rng.randint(1, 3)
    kind = rng.choice(["poly", "sin", "exp", "const", "linear"])
    if kind == "poly":
        f, F = "t^2", 2 / S ** 3
    elif kind == "sin":
        f, F = "sin(t)", 1 / (S ** 2 + 1)
    elif kind == "exp":
        f, F = "exp(t)", 1 / (S - 1)
    elif kind == "const":
        f, F = "1", 1 / S
    else:
        f, F = "t", 1 / S ** 2

    r = _topic(engine, "step_functions", f=f, shift=shift)
    _assert_checks(r)
    got = _field(r, "solution")
    assert got is not None, "no transform"
    want = sympy.exp(-shift * S) * F
    for s0 in (1.1, 2.4):
        assert _close(got.subs(S, s0), want.subs(S, s0), 1e-8), \
            f"L{{u(t-{shift}) f(t-{shift})}} for {f}: {got} vs {want}"


def check_convolution(engine: Engine, rng: random.Random) -> None:
    fk = rng.choice(["one", "t", "exp", "sin"])
    gk = rng.choice(["one", "exp", "cos", "t"])
    fs = {"one": (1, lambda v: 1.0), "t": (TAU, lambda v: v),
          "exp": (sympy.exp(-TAU), lambda v: math.exp(-v)),
          "sin": (sympy.sin(TAU), lambda v: math.sin(v))}[fk]
    gs = {"one": (1, lambda v: 1.0), "exp": (sympy.exp(-TAU), lambda v: math.exp(-v)),
          "cos": (sympy.cos(TAU), lambda v: math.cos(v)),
          "t": (TAU, lambda v: v)}[gk]
    f_text = {"one": "1", "t": "t", "exp": "exp(-t)", "sin": "sin(t)"}[fk]
    g_text = {"one": "1", "exp": "exp(-t)", "cos": "cos(t)", "t": "t"}[gk]
    t0 = rng.choice([0.5, 1.0, 1.5, 2.0])

    r = _topic(engine, "convolution", f=f_text, g=g_text, t=t0)
    _assert_checks(r)
    assert r.get("has_numeric"), "no numeric value"
    want = float(mpmath.quad(lambda v: fs[1](v) * gs[1](t0 - v), [0, t0]))
    assert _close(r["numeric_value"], want, 1e-7), \
        f"({f_text} * {g_text})({t0}) = {r['numeric_value']} vs {want}"


def check_fourier_series(engine: Engine, rng: random.Random) -> None:
    L = rng.choice([1, 2])
    N = 10
    kind = rng.choice(["x", "square", "abs", "cube", "sin", "const", "linear"])
    f_text, f = {
        "x": ("x", X),
        "square": ("x^2", X ** 2),
        "abs": ("abs(x)", sympy.Abs(X)),
        "cube": ("x^3", X ** 3),
        "sin": ("sin(x)", sympy.sin(X)),
        "const": ("2", sympy.Integer(2)),
        "linear": ("x + 1", X + 1),
    }[kind]

    r = _topic(engine, "fourier_series", f=f_text, L=L, n=N)
    _assert_checks(r)
    series = _field(r, "solution")
    assert series is not None, "no series"

    # The series is a finite trigonometric polynomial, so its coefficients are
    # read off exactly instead of integrating a decimal-valued expression.
    expanded = sympy.expand(series)
    trig = {k: (sympy.cos(k * sympy.pi * X / L), sympy.sin(k * sympy.pi * X / L))
            for k in range(1, N + 1)}
    a_got = {k: sympy.simplify(expanded.coeff(trig[k][0])) for k in trig}
    b_got = {k: sympy.simplify(expanded.coeff(trig[k][1])) for k in trig}
    rest = expanded
    for pair in trig.values():
        rest = rest.subs(pair[0], 0).subs(pair[1], 0)
    a0_got = sympy.simplify(rest)

    def coeff(target, k):
        return sympy.integrate(target, (X, -L, L)) / L if k == 0 else \
            sympy.integrate(target * sympy.cos(k * sympy.pi * X / L), (X, -L, L)) / L

    def sine_coeff(target, k):
        return sympy.integrate(target * sympy.sin(k * sympy.pi * X / L), (X, -L, L)) / L

    # The engine prints a_0/2 as the constant term, so the constant part of the
    # series is half the integral mean.
    # The series expression prints six significant digits, so compare with a
    # tolerance that matches the presentation.
    a0_want = coeff(f, 0) / 2
    assert _close(a0_got, a0_want, 2e-5), f"a0/2 {a0_got} vs {a0_want}"
    for k in range(1, N + 1):
        assert _close(a_got[k], coeff(f, k), 2e-5), \
            f"{f_text}: a_{k} {a_got[k]} vs {coeff(f, k)}"
        assert _close(b_got[k], sine_coeff(f, k), 2e-5), \
            f"{f_text}: b_{k} {b_got[k]} vs {sine_coeff(f, k)}"


def check_fourier_convergence(engine: Engine, rng: random.Random) -> None:
    L = rng.choice([1, 2])
    N = rng.choice([4, 5, 6])
    kind = rng.choice(["x", "square", "abs"])
    f_text, f = {"x": ("x", X), "square": ("x^2", X ** 2),
                 "abs": ("abs(x)", sympy.Abs(X))}[kind]
    x0 = rng.choice([0.15, 0.3, 0.45]) * L

    r = _topic(engine, "fourier_convergence", f=f_text, L=L, N=N, x0=x0)
    _assert_checks(r)
    table = next((s for s in r.get("functions") or []
                  if s.startswith("n\t") or "\ta_n\t" in s), None)
    assert table, "no coefficient table"
    rows = [line.split("\t") for line in table.strip().splitlines()[1:]]
    assert len(rows) == N, f"expected {N} rows, got {len(rows)}"
    for row in rows:
        k = int(row[0])
        a_want = sympy.integrate(f * sympy.cos(k * sympy.pi * X / L), (X, -L, L)) / L
        b_want = sympy.integrate(f * sympy.sin(k * sympy.pi * X / L), (X, -L, L)) / L
        assert _close(float(row[1]), a_want, 2e-6), f"a_{k} {row[1]} vs {a_want}"
        assert _close(float(row[2]), b_want, 2e-6), f"b_{k} {row[2]} vs {b_want}"


def check_fourier_transform(engine: Engine, rng: random.Random) -> None:
    w = rng.choice([-2, -1, -0.5, 0, 0.5, 1, 2])
    r = _topic(engine, "fourier_transform", f="exp(-x^2)", w=w)
    _assert_checks(r)
    assert r.get("has_numeric"), "no numeric value"
    want = float(sympy.sqrt(sympy.pi) * sympy.exp(-sympy.Rational(str(w)) ** 2 / 4))
    assert _close(r["numeric_value"], want, 1e-7), \
        f"F{{e^-x^2}}({w}) = {r['numeric_value']} vs {want}"


# ------------------------------------------------------------------ PDE
def _pde_solution(engine: Engine, topic: str, **params):
    r = _topic(engine, topic, **params)
    _assert_checks(r)
    u = _field(r, "solution")
    assert u is not None, "no solution"
    return r, u


def _sine_series(f, L, n, diffusivity_sq):
    """Independent truncation sum b_k sin(k pi x/L) exp(-diffusivity_sq (k pi/L)^2 t)."""
    total = sympy.Integer(0)
    for k in range(1, n + 1):
        basis = sympy.sin(k * sympy.pi * X / L)
        bk = 2 * sympy.integrate(f * basis, (X, 0, L)) / L
        total += (bk * basis *
                  sympy.exp(-diffusivity_sq * (k * sympy.pi / L) ** 2 * T))
    return total


def check_heat(engine: Engine, rng: random.Random) -> None:
    L = rng.choice([1, 2])
    alpha = rng.choice([1, 2, 3])
    n = rng.choice([4, 5, 6])
    kind = rng.choice(["bump", "parabola", "sine", "one"])
    f_text, f = {
        "bump": (f"x*({L} - x)", X * (L - X)),
        "parabola": (f"x*({L} - x)^2", X * (L - X) ** 2),
        "sine": (f"sin(pi*x/{L})", sympy.sin(sympy.pi * X / L)),
        "one": ("1", sympy.Integer(1)),
    }[kind]

    r, u = _pde_solution(engine, "heat", f=f_text, L=L, alpha=alpha, n=n)
    residual = sympy.diff(u, T) - alpha ** 2 * sympy.diff(u, X, 2)
    worst = max(abs(_value(residual, {X: x0, T: t0}))
                for x0 in (0.13, 0.37, 0.61) for t0 in (0.2, 0.8))
    assert worst < 1e-9, f"max |u_t - alpha^2 u_xx| = {worst}"

    # The coefficients are the sine coefficients of f; compare the engine's
    # truncation against an independent one with the same number of terms.
    want = _sine_series(f, L, n, alpha ** 2)
    for x0 in (0.21 * L, 0.43 * L, 0.77 * L):
        for t0 in (0.0, 0.3, 0.9):
            got = _value(u, {X: x0, T: t0})
            ref = _value(want, {X: x0, T: t0})
            assert abs(got - ref) < 1e-6, \
                f"u({x0},{t0}) = {got} vs series {ref}"

    # A profile that vanishes at both ends is reproduced pointwise at t = 0.
    if kind != "one":
        for x0 in (0.21 * L, 0.43 * L, 0.77 * L):
            got = _value(u.subs(T, 0), {X: x0})
            ref = float(sympy.N(f.subs(X, x0)))
            assert abs(got - ref) < 0.03, f"u(x,0) at {x0}: {got} vs {ref}"


def check_wave(engine: Engine, rng: random.Random) -> None:
    L = rng.choice([1, 2])
    a = rng.choice([1, 2])
    n = rng.choice([4, 5, 6])
    kind = rng.choice(["bump", "parabola", "sine"])
    f_text, f = {
        "bump": (f"x*({L} - x)", X * (L - X)),
        "parabola": (f"x*({L} - x)^2", X * (L - X) ** 2),
        "sine": (f"sin(pi*x/{L})", sympy.sin(sympy.pi * X / L)),
    }[kind]

    r, u = _pde_solution(engine, "wave", f=f_text, g="0", L=L, a=a, n=n)
    residual = sympy.diff(u, T, 2) - a * a * sympy.diff(u, X, 2)
    worst = max(abs(_value(residual, {X: x0, T: t0}))
                for x0 in (0.13, 0.37, 0.61) for t0 in (0.2, 0.8))
    assert worst < 1e-9, f"max |u_tt - {a*a} u_xx| = {worst}"
    for x0 in (0.21 * L, 0.43 * L, 0.77 * L):
        got = _value(u.subs(T, 0), {X: x0})
        want = float(sympy.N(f.subs(X, x0)))
        assert abs(got - want) < 0.03, f"u(x,0) at {x0}: {got} vs {want}"


def check_laplace_pde(engine: Engine, rng: random.Random) -> None:
    a = rng.choice([1, 2])
    b = rng.choice([1, 2])
    n = rng.choice([4, 5])
    f_text = rng.choice(["x", "sin(x)", "1"])
    r, u = _pde_solution(engine, "laplace_pde", f=f_text, a=a, b=b, n=n)
    residual = sympy.diff(u, X, 2) + sympy.diff(u, Y, 2)
    worst = max(abs(_value(residual, {X: x0, Y: y0}))
                for x0 in (0.13, 0.37) for y0 in (0.21, 0.73))
    assert worst < 1e-9, f"max |u_xx + u_yy| = {worst}"


def check_pde_classify(engine: Engine, rng: random.Random) -> None:
    A, B, C = rng.randint(-3, 3), rng.randint(-3, 3), rng.randint(-3, 3)
    if A == 0 and B == 0 and C == 0:
        C = 1
    disc = B * B - 4 * A * C
    want = "hyperbolic" if disc > 0 else ("parabolic" if disc == 0 else "elliptic")
    r = _topic(engine, "pde_classify", A=A, B=B, C=C, D=0, E=0, F=0)
    _assert_checks(r)
    got = r["solution"]["plain"]
    assert got == want, f"B^2-4AC = {disc}: {got} instead of {want}"
    assert r["type_id"] == f"pde_{want}", r["type_id"]


def check_pde_first_order(engine: Engine, rng: random.Random) -> None:
    a, b, c = rng.choice([(1, 1, 0), (2, 1, 0), (1, 2, 1), (1, -1, 0), (3, 2, 1)])
    f_text, f = rng.choice([("x^2", X ** 2), ("sin(x)", sympy.sin(X)),
                            ("exp(x)", sympy.exp(X)), ("1", sympy.Integer(1)),
                            ("x", X)])
    r, u = _pde_solution(engine, "pde_first_order", f=f_text, a=a, b=b, c=c)
    residual = sympy.simplify(a * sympy.diff(u, X) + b * sympy.diff(u, Y) - c)
    assert residual == 0, f"residual {residual}"
    for x0 in (0.3, 0.8):
        assert _close(u.subs(Y, 0).subs(X, x0), f.subs(X, x0), 1e-9), \
            f"u(x,0) at {x0} does not match the profile"


def check_pde_characteristics(engine: Engine, rng: random.Random) -> None:
    a, b = rng.choice([(1, 1), (2, 1), (1, 2), (1, -1)])
    p, q = rng.choice([(0, 0), (0, 1), (1, 0), (1, 2), (-1, 1)])
    f_text, f = rng.choice([("x^2", X ** 2), ("sin(x)", sympy.sin(X)),
                            ("exp(x)", sympy.exp(X)), ("1", sympy.Integer(1))])
    r, u = _pde_solution(engine, "pde_characteristics", f=f_text, a=a, b=b, p=p, q=q)
    residual = sympy.simplify(a * sympy.diff(u, X) + b * sympy.diff(u, Y)
                              - p * u - q)
    assert residual == 0, f"residual {residual}"
    for x0 in (0.3, 0.8):
        assert _close(u.subs(Y, 0).subs(X, x0), f.subs(X, x0), 1e-9), \
            f"u(x,0) at {x0} does not match the profile"


# ------------------------------------------------------------------ eigenproblems
def check_sturm_liouville(engine: Engine, rng: random.Random) -> None:
    p = rng.choice([1, 2, 3])
    q = rng.choice([0, 1, 2])
    w = rng.choice([1, 2])
    K = 3
    r = _topic(engine, "sturm_liouville", p=str(p), q=str(q), w=str(w),
               a=0, b=1, N=120, K=K)
    _assert_checks(r)
    text = r["solution"]["plain"]
    values = [float(m) for m in re.findall(r"lambda_\d+ = ([0-9.eE+-]+)", text)]
    assert len(values) == K, text
    for i, got in enumerate(values, start=1):
        want = ((i * math.pi) ** 2 * p + q) / w
        assert abs(got - want) <= 0.005 * want, \
            f"lambda_{i} = {got}, expected {want}"


def check_series_power(engine: Engine, rng: random.Random) -> None:
    p = rng.choice([0, 1, -1, 2])
    q = rng.choice([1, 2, -1])
    terms = 6
    r = _topic(engine, "series_power", p=str(p), q=str(q), x0=0, terms=terms)
    _assert_checks(r)
    bases = [s.split("=", 1)[1].strip().replace("+ ...", "").replace("...", "")
             for s in r.get("functions") or [] if s.startswith("y")]
    assert len(bases) == 2, r.get("functions")
    for basis in bases:
        y = _expr(basis)
        residual = sympy.expand(sympy.diff(y, X, 2) + p * sympy.diff(y, X) + q * y)
        poly = sympy.Poly(residual, X)
        for (k,), c in poly.terms():
            assert k > terms - 3 or c == 0, \
                f"y'' + {p} y' + {q} y has x^{k} coefficient {c}"


def check_special_legendre(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(0, 6)
    x0 = rng.choice([-0.8, -0.5, -0.25, 0.25, 0.5, 0.8])
    r = _topic(engine, "special_legendre", n=n, x=x0)
    _assert_checks(r)
    got = _field(r, "value")
    assert got is not None, "no value"
    want = sympy.legendre(n, sympy.Rational(str(x0)))
    assert _close(got, want, 1e-9), f"P_{n}({x0}) = {got} vs {want}"


def check_special_bessel(engine: Engine, rng: random.Random) -> None:
    nu = rng.randint(0, 3)
    x0 = rng.choice([0.5, 1.0, 1.5, 2.0, 2.5])
    r = _topic(engine, "special_bessel", nu=nu, x=x0, terms=30)
    _assert_checks(r)
    got = _field(r, "value")
    assert got is not None, "no value"
    want = float(mpmath.besselj(nu, x0))
    assert _close(got, want, 1e-8), f"J_{nu}({x0}) = {got} vs {want}"


def check_euler_equations(engine: Engine, rng: random.Random) -> None:
    b = rng.choice([0, 1, -1, 2])
    c = rng.choice([1, 2, 3, 5])
    r = _topic(engine, "euler_equations", a=1, b=b, c=c, d=0)
    _assert_checks(r)
    solution = _field(r, "solution")
    assert solution is not None, "no solution"
    for pick in ((1, 0), (0, 1)):
        y = solution.subs({sympy.Symbol("C1"): pick[0],
                           sympy.Symbol("C2"): pick[1]})
        y = y.replace(sympy.Abs(X), X)
        residual = sympy.simplify(X ** 2 * sympy.diff(y, X, 2)
                                  + b * X * sympy.diff(y, X) + c * y)
        assert residual == 0, f"basis {pick} gives residual {residual}"


# ------------------------------------------------------------------ dynamical systems
def _portrait_kind(a, b, c, d):
    tr = a + d
    det = a * d - b * c
    disc = tr * tr - 4 * det
    if det < 0:
        return "saddle"
    if disc > 0:
        return "stable_node" if tr < 0 else "unstable_node"
    if disc == 0:
        return "stable_degenerate_node" if tr < 0 else "unstable_degenerate_node"
    if tr == 0:
        return "center"
    return "stable_spiral" if tr < 0 else "unstable_spiral"


def check_phase_portrait(engine: Engine, rng: random.Random) -> None:
    while True:
        a, b, c, d = (rng.randint(-3, 3) for _ in range(4))
        tr, det = a + d, a * d - b * c
        disc = tr * tr - 4 * det
        if det != 0 and abs(disc) > 1:
            break
    want = _portrait_kind(a, b, c, d)
    r = _topic(engine, "phase_portrait", a=a, b=b, c=c, d=d)
    _assert_checks(r)
    assert r["type_id"] == want, \
        f"A=[[{a},{b}],[{c},{d}]]: {r['type_id']} instead of {want}"


def check_linear_system(engine: Engine, rng: random.Random) -> None:
    while True:
        a, b, c, d = (rng.randint(-3, 3) for _ in range(4))
        tr, det = a + d, a * d - b * c
        disc = tr * tr - 4 * det
        if det != 0 and abs(disc) > 1:
            break
    want = _portrait_kind(a, b, c, d)
    r = _topic(engine, "linear_system", a=a, b=b, c=c, d=d)
    _assert_checks(r)
    assert r["type_id"] == want, \
        f"A=[[{a},{b}],[{c},{d}]]: {r['type_id']} instead of {want}"


def _matrix_from_text(text: str):
    body = text.split("=", 1)[1].strip()
    rows = [row.strip() for row in body.strip("[]").split(";")]
    out = []
    for row in rows:
        cells = [c.strip() for c in row.strip("[]").split(",")]
        out.append([_expr(c) for c in cells])
    return out


def check_system_fundamental(engine: Engine, rng: random.Random) -> None:
    while True:
        a, b, c, d = (rng.randint(-2, 2) for _ in range(4))
        if a * d - b * c != 0 and abs((a + d) ** 2 - 4 * (a * d - b * c)) > 1:
            break
    text = f"[[{a},{b}],[{c},{d}]]"
    r = _topic(engine, "system_fundamental", matrix=text)
    _assert_checks(r)
    phi = _matrix_from_text(r["solution"]["plain"])
    assert len(phi) == 2 and all(len(row) == 2 for row in phi), r["solution"]["plain"]
    for i in range(2):
        for j in range(2):
            assert _close(phi[i][j].subs(T, 0), 1 if i == j else 0, 1e-9), \
                "Phi(0) is not the identity"
    A = [[a, b], [c, d]]
    t0 = 0.41
    for i in range(2):
        for j in range(2):
            lhs = sympy.diff(phi[i][j], T).subs(T, t0)
            rhs = sum(A[i][k] * phi[k][j].subs(T, t0) for k in range(2))
            assert _close(lhs, rhs, 1e-6), f"Phi' = A Phi fails at ({i},{j})"


def check_critical_points(engine: Engine, rng: random.Random) -> None:
    a, b, c, d = (rng.randint(-2, 2) for _ in range(4))
    f = f"x + {a}*x^2 + {b}*x*y"
    g = f"y + {c}*y^2 + {d}*x*y"
    r = _topic(engine, "critical_points", f=f, g=g,
               xmin=-3, xmax=3, ymin=-3, ymax=3)
    _assert_checks(r)
    text = r["solution"]["plain"]
    pairs = [(float(px), float(py)) for px, py in
             re.findall(r"P\d+ = \((-?[0-9.eE+-]+), (-?[0-9.eE+-]+)\)", text)]
    assert pairs, f"no critical points in {text}"
    fs = _expr(f)
    gs = _expr(g)

    def zero_tol(expr, px, py):
        # The engine prints six significant digits and stops Newton at a
        # degenerate point with an O(1e-6) coordinate error, so the residual at
        # the printed point is bounded by the local gradient times that error.
        grad = abs(_value(sympy.diff(expr, X), {X: px, Y: py})) + \
            abs(_value(sympy.diff(expr, Y), {X: px, Y: py}))
        return 1e-5 * (1.0 + grad)

    for px, py in pairs:
        assert abs(_value(fs, {X: px, Y: py})) < zero_tol(fs, px, py), \
            f"P=({px},{py}) is not a zero of f"
        assert abs(_value(gs, {X: px, Y: py})) < zero_tol(gs, px, py), \
            f"P=({px},{py}) is not a zero of g"


def check_liapunov(engine: Engine, rng: random.Random) -> None:
    a = rng.choice([-1, -2, 1])
    b = rng.choice([-1, -2, 1])
    r = _topic(engine, "liapunov", f=f"{a}*x", g=f"{b}*y", V="x^2 + y^2")
    _assert_checks(r)
    functions = r.get("functions") or []
    v_line = next((s for s in functions if s.startswith("V'(x,y)")), None)
    assert v_line, functions
    v_prime = _expr(v_line.split("=", 1)[1])
    want = sympy.simplify(sympy.diff(X ** 2 + Y ** 2, X) * (a * X)
                          + sympy.diff(X ** 2 + Y ** 2, Y) * (b * Y))
    assert sympy.simplify(v_prime - want) == 0, f"V' = {v_prime} vs {want}"

    # Re-sample the circle independently and require the engine's verdict to
    # match the sign of V' it reports.
    samples = [float(sympy.N(want.subs({X: 0.1 * math.cos(th),
                                        Y: 0.1 * math.sin(th)})))
               for th in [i * math.pi / 16 for i in range(32)]]
    verdict = (r["solution"]["plain"] if isinstance(r.get("solution"), dict) else "")
    if max(samples) < 0:
        assert verdict.startswith("asymptotically stable"), verdict
    elif min(samples) > 0:
        assert verdict.startswith("unstable"), verdict
    else:
        assert verdict.startswith("inconclusive"), verdict


# ------------------------------------------------------------------ numerics
def _rk4(fs, x0, y0, h, n):
    x, y = x0, y0
    for _ in range(n):
        k1 = fs(x, y)
        k2 = fs(x + h / 2, y + h * k1 / 2)
        k3 = fs(x + h / 2, y + h * k2 / 2)
        k4 = fs(x + h, y + h * k3)
        y += h * (k1 + 2 * k2 + 2 * k3 + k4) / 6
        x += h
    return x, y


def _euler(fs, x0, y0, h, n):
    x, y = x0, y0
    for _ in range(n):
        y += h * fs(x, y)
        x += h
    return x, y


def _heun(fs, x0, y0, h, n):
    x, y = x0, y0
    for _ in range(n):
        k1 = fs(x, y)
        k2 = fs(x + h, y + h * k1)
        y += h * (k1 + k2) / 2
        x += h
    return x, y


def _numeric_case(engine, rng, topic, method):
    kind = rng.choice(["x+y", "y", "2*x", "sin(x)+y", "x*y"])
    fs = {
        "x+y": lambda x, y: x + y,
        "y": lambda x, y: y,
        "2*x": lambda x, y: 2 * x,
        "sin(x)+y": lambda x, y: math.sin(x) + y,
        "x*y": lambda x, y: x * y,
    }[kind]
    x0 = rng.choice([0.0, 0.5])
    y0 = rng.choice([0.5, 1.0, 2.0])
    h = 0.1
    n = 10
    r = _topic(engine, topic, f=kind, x0=x0, y0=y0, h=h, n=n)
    _assert_checks(r)
    assert r.get("has_numeric"), "no numeric value"
    _, want = method(fs, x0, y0, h, n)
    assert _close(r["numeric_value"], want, 1e-9), \
        f"{topic} {kind} from ({x0},{y0}): {r['numeric_value']} vs {want}"


def check_rk4(engine: Engine, rng: random.Random) -> None:
    _numeric_case(engine, rng, "rk4", _rk4)


def check_euler(engine: Engine, rng: random.Random) -> None:
    _numeric_case(engine, rng, "euler", _euler)


def check_heun(engine: Engine, rng: random.Random) -> None:
    _numeric_case(engine, rng, "heun", _heun)


def check_multistep(engine: Engine, rng: random.Random) -> None:
    kind = rng.choice(["y", "x+y", "2*x"])
    fs = {"y": lambda x, y: y, "x+y": lambda x, y: x + y,
          "2*x": lambda x, y: 2 * x}[kind]
    x0, y0, h, n = 0.0, 1.0, 0.1, 10
    r = _topic(engine, "multistep", f=kind, x0=x0, y0=y0, h=h, n=n, order=2)
    _assert_checks(r)
    # Independent Adams-Bashforth 2 with an RK4 starter.
    xs, ys = x0, y0
    xs, y1 = _rk4(fs, xs, ys, h, 1)
    for _ in range(n - 1):
        y2 = y1 + h * (3 * fs(xs, y1) - fs(xs - h, ys)) / 2
        xs, ys, y1 = xs + h, y1, y2
    assert _close(r["numeric_value"], y1, 1e-9), \
        f"multistep {kind}: {r['numeric_value']} vs AB2 {y1}"


def check_error_convergence(engine: Engine, rng: random.Random) -> None:
    kind = rng.choice(["x+y", "y", "2*x"])
    fs = {"x+y": lambda x, y: x + y, "y": lambda x, y: y,
          "2*x": lambda x, y: 2 * x}[kind]
    exact_text = {"x+y": "2*exp(x) - x - 1", "y": "exp(x)", "2*x": "x^2 + 1"}[kind]
    method = rng.choice([1, 2, 3])
    r = _topic(engine, "error_convergence", f=kind, exact=exact_text,
               x0=0, y0=1, h=0.1, n=10, method=method)
    _assert_checks(r)
    assert r.get("has_numeric"), "no numeric value"
    ref = {"1": _euler, "2": _heun, "3": _rk4}[str(method)]
    _, want = ref(fs, 0.0, 1.0, 0.1, 10)
    assert _close(r["numeric_value"], want, 1e-9), \
        f"error_convergence method {method}: {r['numeric_value']} vs {want}"


# ------------------------------------------------------------------ models
def check_growth_decay(engine: Engine, rng: random.Random) -> None:
    k = rng.choice([-0.3, -0.2, 0.1, 0.2, 0.5])
    y0 = rng.choice([10, 25, 50])
    t0 = rng.choice([1.0, 2.5, 4.0])
    r = _topic(engine, "growth_decay", k=k, y0=y0, t=t0)
    _assert_checks(r)
    want = y0 * math.exp(k * t0)
    assert _close(r["numeric_value"], want, 1e-9), \
        f"y({t0}) = {r['numeric_value']} vs {want}"


def check_cooling(engine: Engine, rng: random.Random) -> None:
    k = rng.choice([0.05, 0.1, 0.2])
    room = rng.choice([10, 20, 25])
    t0 = rng.choice([5.0, 10.0])
    T0 = rng.choice([60, 80, 100])
    r = _topic(engine, "cooling", k=k, room=room, t0=0, t=t0)
    _assert_checks(r)
    # The topic starts from the engine's own default initial temperature.
    start = _value(_field(r, "solution"), {T: 0})
    want = room + (start - room) * math.exp(-k * t0)
    assert _close(r["numeric_value"], want, 1e-9), \
        f"T({t0}) = {r['numeric_value']} vs {want}"


def check_logistic(engine: Engine, rng: random.Random) -> None:
    K = rng.choice([50, 100, 200])
    p0 = rng.choice([5, 10, 20])
    rate = rng.choice([0.2, 0.5, 1.0])
    t0 = rng.choice([2.0, 5.0])
    r = _topic(engine, "logistic", K=K, p0=p0, r=rate, t=t0)
    _assert_checks(r)
    want = K / (1 + (K / p0 - 1) * math.exp(-rate * t0))
    assert _close(r["numeric_value"], want, 1e-9), \
        f"P({t0}) = {r['numeric_value']} vs {want}"


def check_mixing(engine: Engine, rng: random.Random) -> None:
    V0 = rng.choice([50, 100])
    rin = rng.choice([1, 2])
    rout = rin
    cin = rng.choice([0.5, 1.0])
    y0 = rng.choice([0, 10])
    t0 = rng.choice([2.0, 5.0])
    r = _topic(engine, "mixing", V0=V0, rin=rin, cin=cin, rout=rout, q0=y0, t=t0)
    _assert_checks(r)
    want = V0 * cin + (y0 - V0 * cin) * math.exp(-rout * t0 / V0)
    assert _close(r["numeric_value"], want, 1e-9), \
        f"Q({t0}) = {r['numeric_value']} vs {want}"


def check_falling_body(engine: Engine, rng: random.Random) -> None:
    g = 9.8
    k = rng.choice([0.1, 0.2, 0.5])
    m = rng.choice([1, 2, 5])
    t0 = rng.choice([2.0, 3.0])
    r = _topic(engine, "falling_body", g=g, k=k, m=m, v0=0, t=t0)
    _assert_checks(r)
    terminal = m * g / k
    want = terminal * (1 - math.exp(-k * t0 / m))
    assert _close(r["numeric_value"], want, 1e-8), \
        f"v({t0}) = {r['numeric_value']} vs {want}"


def check_predator_prey(engine: Engine, rng: random.Random) -> None:
    a = rng.choice([1.0, 1.1])
    b = rng.choice([0.1, 0.4])
    c = rng.choice([0.1, 0.4])
    d = rng.choice([0.075, 0.1])
    x0, y0 = rng.choice([(10.0, 5.0), (5.0, 2.0), (8.0, 3.0)])
    t0 = 2.0
    r = _topic(engine, "predator_prey", a=a, b=b, c=c, d=d,
               x0=x0, y0=y0, t=t0)
    _assert_checks(r)
    # Independent RK4 with many steps.
    steps = 20000
    h = t0 / steps
    xs, ys = x0, y0
    for _ in range(steps):
        def rate(px, py):
            return (a * px - b * px * py, -c * py + d * px * py)
        k1 = rate(xs, ys)
        k2 = rate(xs + h * k1[0] / 2, ys + h * k1[1] / 2)
        k3 = rate(xs + h * k2[0] / 2, ys + h * k2[1] / 2)
        k4 = rate(xs + h * k3[0], ys + h * k3[1])
        xs += h * (k1[0] + 2 * k2[0] + 2 * k3[0] + k4[0]) / 6
        ys += h * (k1[1] + 2 * k2[1] + 2 * k3[1] + k4[1]) / 6
    text = r["solution"]["plain"]
    match = re.search(r"\(([-0-9.eE+]+), ([-0-9.eE+]+)\)", text)
    assert match, text
    gx, gy = float(match.group(1)), float(match.group(2))
    assert abs(gx - xs) <= 1e-3 * max(1.0, abs(xs)), f"x({t0}) {gx} vs {xs}"
    assert abs(gy - ys) <= 1e-3 * max(1.0, abs(ys)), f"y({t0}) {gy} vs {ys}"


def check_bvp_occurrence(engine: Engine, rng: random.Random) -> None:
    case = rng.choice(["heat_rod", "string", "beam", "ivp", "eigen"])
    r = _topic(engine, "bvp_occurrence", case=case)
    _assert_checks(r)
    assert r["type_id"] == "bvp_occurrence", r["type_id"]
    text = (r["solution"]["plain"] if isinstance(r.get("solution"), dict) else "")
    keywords = {"heat_rod": "boundary", "string": "boundary", "beam": "higher-order",
                "ivp": "initial", "eigen": "eigenvalue"}
    assert keywords[case] in text.lower(), f"{case}: {text}"


# ------------------------------------------------------------------ transforms, part 2
def _heaviside(expr):
    """Turn the engine's step function u(t - a) into SymPy's Heaviside."""
    u = sympy.Function("u")
    for atom in list(expr.atoms(sympy.Function)):
        if atom.func == u:
            expr = expr.subs(atom, sympy.Heaviside(atom.args[0], 1))
    return expr


def _laplace(expr):
    return sympy.simplify(sympy.laplace_transform(expr, T, S, noconds=True))


def check_impulse(engine: Engine, rng: random.Random) -> None:
    a = rng.choice([1, 2])
    b = rng.choice([0, 1, 3])
    c = rng.choice([1, 2, 4])
    k = rng.choice([1, 2, -1])
    shift = rng.choice([1.0, 2.0])
    y0 = rng.randint(-1, 1)
    v0 = rng.randint(-1, 1)

    r = _topic(engine, "impulse", a=a, b=b, c=c, k=k, shift=shift, y0=y0, v0=v0)
    _assert_checks(r)
    y = _heaviside(_field(r, "solution"))
    assert y is not None, "no impulse response"

    assert _close(_value(y, {T: 0}), y0, 1e-9), "y(0) does not match"
    assert _close(_value(sympy.diff(y, T), {T: 0}), v0, 1e-9), \
        "y'(0) does not match"
    # Away from the impulse the equation is homogeneous.
    residual = a * sympy.diff(y, T, 2) + b * sympy.diff(y, T) + c * y
    for t0 in (0.17, shift - 0.31, shift + 0.29, shift + 1.13):
        if t0 <= 0.01:
            continue
        assert abs(_value(residual, {T: t0})) < 1e-7, \
            f"residual at t={t0}: {_value(residual, {T: t0})}"
    # The impulse produces a jump of k/a in the first derivative.
    eps = 1e-6
    dy = sympy.diff(y, T)
    left = _value(dy, {T: shift - eps})
    right = _value(dy, {T: shift + eps})
    assert _close(right - left, k / a, 2e-3), \
        f"jump in y' = {right - left}, expected {k / a}"
    assert abs(_value(y, {T: shift - eps}) - _value(y, {T: shift + eps})) < 2e-4, \
        "y is not continuous at the impulse"


def check_discontinuous_forcing(engine: Engine, rng: random.Random) -> None:
    a = rng.choice([1, 2])
    b = rng.choice([0, 1, 3])
    c = rng.choice([1, 2, 4])
    shift = rng.choice([1.0, 2.0])
    y0 = rng.randint(-1, 1)
    v0 = rng.randint(-1, 1)
    kind = rng.choice(["1", "t", "sin", "cos", "exp", "square"])
    f_text, f = {
        "1": ("1", sympy.Integer(1)),
        "t": ("t", T),
        "sin": ("sin(t)", sympy.sin(T)),
        "cos": ("cos(t)", sympy.cos(T)),
        "exp": ("exp(-t)", sympy.exp(-T)),
        "square": ("t^2", T ** 2),
    }[kind]

    r = _topic(engine, "discontinuous_forcing", f=f_text, a=a, b=b, c=c,
               shift=shift, y0=y0, v0=v0)
    _assert_checks(r)
    y = _heaviside(_field(r, "solution"))
    assert y is not None, "no solution"

    assert _close(_value(y, {T: 0}), y0, 1e-9), "y(0) does not match"
    assert _close(_value(sympy.diff(y, T), {T: 0}), v0, 1e-9), \
        "y'(0) does not match"
    # The forcing is f(t) before the switch and zero after it.
    left = a * sympy.diff(y, T, 2) + b * sympy.diff(y, T) + c * y - f
    right = a * sympy.diff(y, T, 2) + b * sympy.diff(y, T) + c * y
    for t0 in (0.17, shift - 0.31):
        assert abs(_value(left, {T: t0})) < 1e-7, \
            f"residual before the switch at t={t0}: {_value(left, {T: t0})}"
    for t0 in (shift + 0.29, shift + 1.13):
        assert abs(_value(right, {T: t0})) < 1e-7, \
            f"residual after the switch at t={t0}: {_value(right, {T: t0})}"
    eps = 1e-6
    assert abs(_value(y, {T: shift - eps}) - _value(y, {T: shift + eps})) < 1e-4, \
        "y is not continuous at the switch"


def check_fourier_even_odd(engine: Engine, rng: random.Random) -> None:
    L = rng.choice([1, 2])
    N = rng.choice([4, 6, 8])
    kind = rng.choice(["x", "square", "linear", "sin", "const"])
    f_text, f = {
        "x": ("x", X),
        "square": ("x^2", X ** 2),
        "linear": ("x + 1", X + 1),
        "sin": ("sin(x)", sympy.sin(X)),
        "const": ("2", sympy.Integer(2)),
    }[kind]

    r = _topic(engine, "fourier_even_odd", f=f_text, L=L, N=N)
    _assert_checks(r)
    table = next((t for t in r.get("functions") or []
                  if t.startswith("n\ta_n (cos)")), None)
    assert table, "no coefficient table"
    rows = [line.split("\t") for line in table.strip().splitlines()[1:]]
    assert len(rows) == min(N, 8), f"expected {min(N, 8)} rows, got {len(rows)}"
    for row in rows:
        k = int(row[0])
        a_want = sympy.integrate(f * sympy.cos(k * sympy.pi * X / L),
                                 (X, -L, L)) / L
        b_want = sympy.integrate(f * sympy.sin(k * sympy.pi * X / L),
                                 (X, -L, L)) / L
        assert _close(float(row[1]), a_want, 2e-6), f"a_{k} {row[1]} vs {a_want}"
        assert _close(float(row[2]), b_want, 2e-6), f"b_{k} {row[2]} vs {b_want}"


# ------------------------------------------------------------------ boundary value problems
def _bvp_table(response: dict):
    table = next((t for t in response.get("functions") or []
                  if t.startswith("i\tx\ty")), None)
    if table is None:
        table = next((s.get("note") or "" for s in response.get("steps") or []
                      if (s.get("note") or "").startswith("i\tx\ty")), None)
    assert table, "no grid table"
    return [(float(r[1]), float(r[2]))
            for r in (line.split("\t") for line in table.strip().splitlines()[1:])]


def check_bvp_two_point(engine: Engine, rng: random.Random) -> None:
    case = rng.choice(["cubic", "sinh", "exp"])
    if case == "cubic":
        p, q, f_text = "0", "0", "6*x"
        exact = lambda x: x - x ** 3
        alpha, beta = 0.0, 0.0
    elif case == "sinh":
        p, q, f_text = "0", "1", "0"
        exact = lambda x: math.sinh(x) / math.sinh(1.0)
        alpha, beta = 0.0, 1.0
    else:
        p, q, f_text = "1", "0", "0"
        exact = lambda x: (math.exp(x) - 1) / (math.e - 1)
        alpha, beta = 0.0, 1.0

    r = _topic(engine, "bvp_two_point", p=p, q=q, f=f_text, a=0, b=1,
               alpha=alpha, beta=beta, N=40)
    _assert_checks(r)
    grid = _bvp_table(r)
    assert grid, "empty grid"
    for x, y in grid:
        want = exact(x)
        assert abs(y - want) <= 2e-4 * (1 + abs(want)), \
            f"{case}: y({x}) = {y} vs {want}"


# ------------------------------------------------------------------ dynamical systems, part 2
def _equilibria(response: dict):
    text = response["solution"]["plain"] if isinstance(response.get("solution"), dict) else ""
    out = []
    for m in re.finditer(r"E\d+ = \(([-0-9.eE+]+), ([-0-9.eE+]+)\)", text):
        out.append((float(m.group(1)), float(m.group(2))))
    return out, text


def check_local_linearization(engine: Engine, rng: random.Random) -> None:
    a, b, c, d = (rng.randint(-2, 2) for _ in range(4))
    f_text = f"x + {a}*x^2 + {b}*x*y"
    g_text = f"y + {c}*y^2 + {d}*x*y"
    r = _topic(engine, "local_linearization", f=f_text, g=g_text,
               xmin=-3, xmax=3, ymin=-3, ymax=3)
    _assert_checks(r)
    points, text = _equilibria(r)
    assert points, f"no equilibria in {text}"
    f = _expr(f_text)
    g = _expr(g_text)
    jac = sympy.Matrix([[sympy.diff(f, X), sympy.diff(f, Y)],
                        [sympy.diff(g, X), sympy.diff(g, Y)]])
    jac_texts = re.findall(r"J = \[\[([-0-9.eE+]+), ([-0-9.eE+]+)\], "
                           r"\[([-0-9.eE+]+), ([-0-9.eE+]+)\]\]", text)
    assert len(jac_texts) == len(points), f"{len(jac_texts)} Jacobians for {len(points)} points"
    for (px, py), row in zip(points, jac_texts):
        assert abs(_value(f, {X: px, Y: py})) < 1e-5, f"f({px},{py}) != 0"
        assert abs(_value(g, {X: px, Y: py})) < 1e-5, f"g({px},{py}) != 0"
        want = jac.subs({X: px, Y: py})
        for i in range(2):
            for j in range(2):
                got = float(row[2 * i + j])
                ref = complex(sympy.N(want[i, j]))
                assert abs(got - ref) <= 2e-3 * (1 + abs(ref)), \
                    f"J[{i}][{j}] at ({px},{py}): {got} vs {ref}"


def check_competing_species(engine: Engine, rng: random.Random) -> None:
    a, b, c = rng.choice([1.0, 2.0]), rng.choice([0.3, 0.5]), rng.choice([0.2, 0.4])
    d, e, f = rng.choice([0.8, 1.0]), rng.choice([0.4, 0.6]), rng.choice([0.3, 0.5])
    r = _topic(engine, "competing_species", a=a, b=b, c=c, d=d, e=e, f=f)
    _assert_checks(r)
    points, text = _equilibria(r)
    assert points, text
    for px, py in points:
        assert abs(px * (a - b * px - c * py)) < 1e-6, f"x'({px},{py}) != 0"
        assert abs(py * (d - e * px - f * py)) < 1e-6, f"y'({px},{py}) != 0"
    for m in re.finditer(r"E\d+ = \([-0-9.eE+]+, [-0-9.eE+]+\).*?"
                         r"\[tr=([-0-9.eE+]+), det=([-0-9.eE+]+)\]", text):
        tr, det = float(m.group(1)), float(m.group(2))
        assert math.isfinite(tr) and math.isfinite(det)


# ------------------------------------------------------------------ series and special functions
def check_series_frobenius(engine: Engine, rng: random.Random) -> None:
    cases = [
        ("-1/(2*x)", "(1+x)/(2*x^2)"),
        ("0", "(x-2)/x^2"),
        ("0", "(x-6)/x^2"),
        ("1/x", "(x-1)/x^2"),
        ("1/x", "(x-4)/x^2"),
        ("2/x", "(x-2)/x^2"),
        ("0", "1/(4*x^2)"),
        ("1/x", "0"),
    ]
    p_text, q_text = rng.choice(cases)
    terms = rng.randint(4, 10)
    r = _topic(engine, "series_frobenius", p=p_text, q=q_text, x0=0, terms=terms)
    _assert_checks(r)
    line = next((s for s in r.get("functions") or [] if s.startswith("y1 =")), None)
    assert line, r.get("functions")
    body = line.split("=", 1)[1].strip().replace("+ ...", "").replace("...", "")
    y = _expr(body)
    p = _expr(p_text.replace("x", "x"))
    q = _expr(q_text)
    residual = sympy.expand(X ** 2 * sympy.diff(y, X, 2)
                            + X ** 2 * p * sympy.diff(y, X) + X ** 2 * q * y)
    highest = max(term.as_powers_dict().get(X, 0)
                  for term in sympy.Add.make_args(sympy.expand(y)))
    # A truncated Frobenius series leaves a residual of the order of the first
    # omitted term, so its leading power is one past the last included one.
    for x0 in (1e-3, 1e-4):
        got = abs(complex(sympy.N(residual.subs(X, x0))))
        bound = 100.0 * x0 ** (highest + 1)
        assert got <= bound, f"residual {got} > {bound} at x={x0} for {p_text}, {q_text}"


def check_bessel_series(engine: Engine, rng: random.Random) -> None:
    nu = rng.choice([0, 1, 2])
    L = rng.choice([1, 2])
    N = rng.choice([4, 5, 6])
    kind = rng.choice(["1-x^2", "x", "one"])
    f_text, f = {
        "1-x^2": ("1 - x^2", 1 - X ** 2),
        "x": ("x", X),
        "one": ("1", sympy.Integer(1)),
    }[kind]
    r = _topic(engine, "bessel_series", f=f_text, nu=nu, L=L, N=N, x0=0.5 * L)
    _assert_checks(r)
    table = next((t for t in r.get("functions") or [] if t.startswith("n\talpha_n")), None)
    assert table, "no Bessel table"
    rows = [line.split("\t") for line in table.strip().splitlines()[1:]]
    assert len(rows) == N, f"expected {N} rows, got {len(rows)}"
    for row in rows:
        alpha = float(row[1])
        c_got = float(row[2])
        zero = mpmath.besselj(nu, alpha)
        assert abs(zero) < 1e-6, f"alpha={alpha} is not a zero of J_{nu}"
        integral = mpmath.quad(
            lambda x: x * float(f.subs(X, x)) * mpmath.besselj(nu, alpha * x / L),
            [0, L])
        norm = (L ** 2) * mpmath.besselj(nu + 1, alpha) ** 2
        c_want = 2 * integral / norm
        assert abs(c_got - c_want) <= 2e-5 * (1 + abs(c_want)), \
            f"c for alpha={alpha}: {c_got} vs {c_want}"


def check_orthogonal_series(engine: Engine, rng: random.Random) -> None:
    N = rng.choice([4, 5, 6])
    kind = rng.choice(["square", "linear", "x"])
    f_text, f = {
        "square": ("x^2", X ** 2),
        "linear": ("x + 1", X + 1),
        "x": ("x", X),
    }[kind]
    r = _topic(engine, "orthogonal_series", f=f_text, family="legendre",
               a=-1, b=1, N=N, x0=0)
    _assert_checks(r)
    table = next((t for t in r.get("functions") or [] if t.startswith("n\tc_n")), None)
    assert table, "no coefficient table"
    rows = [line.split("\t") for line in table.strip().splitlines()[1:]]
    assert len(rows) == N + 1, f"expected {N + 1} rows, got {len(rows)}"
    for row in rows:
        k = int(row[0])
        c_got = float(row[1])
        norm_got = float(row[2])
        pn = sympy.legendre(k, X)
        norm = sympy.integrate(pn ** 2, (X, -1, 1))
        c_want = sympy.integrate(f * pn, (X, -1, 1)) / norm
        assert _close(norm_got, norm, 1e-7), f"||P_{k}||^2 = {norm_got} vs {norm}"
        assert _close(c_got, c_want, 2e-5), f"c_{k} = {c_got} vs {c_want}"


def check_heat_other_bc(engine: Engine, rng: random.Random) -> None:
    bc = rng.choice(["dirichlet", "insulated"])
    L = rng.choice([1, 2])
    alpha = rng.choice([1, 2])
    N = rng.choice([3, 4, 5])
    kind = rng.choice(["bump", "sine", "linear"])
    f_text, f = {
        "bump": (f"x*({L} - x)", X * (L - X)),
        "sine": (f"sin(pi*x/{L})", sympy.sin(sympy.pi * X / L)),
        "linear": ("x", X),
    }[kind]
    r = _topic(engine, "heat_other_bc", bc=bc, f=f_text, L=L, alpha=alpha, N=N,
               u0=0, u1=0, h=1, x0=0.5 * L)
    _assert_checks(r)
    table = next((t for t in r.get("functions") or [] if t.startswith("n\tlambda_n")), None)
    assert table, "no mode table"
    rows = [line.split("\t") for line in table.strip().splitlines()[1:]]
    assert len(rows) == N, f"expected {N} rows, got {len(rows)}"

    if bc == "dirichlet":
        steady = 0
        modes = [(k, sympy.sin(k * sympy.pi * X / L)) for k in range(1, N + 1)]
        norms = [L / 2] * N
    else:
        steady = sympy.integrate(f, (X, 0, L)) / L
        modes = [(0, sympy.Integer(1))] + \
                [(k, sympy.cos(k * sympy.pi * X / L)) for k in range(1, N)]
        norms = [L] + [L / 2] * (N - 1)

    for row, (k, phi), norm in zip(rows, modes, norms):
        lam_got = float(row[1])
        c_got = float(row[2])
        lam_want = (k * sympy.pi / L) ** 2
        c_want = sympy.integrate((f - steady) * phi, (X, 0, L)) / norm
        assert _close(lam_got, lam_want, 1e-5), f"lambda_{k} = {lam_got} vs {lam_want}"
        assert _close(c_got, c_want, 2e-5), f"c_{k} = {c_got} vs {c_want}"


# ------------------------------------------------------------------ numerics, part 2
def check_system_rk4(engine: Engine, rng: random.Random) -> None:
    kind = rng.choice(["linear", "rotate", "product"])
    fs = {
        "linear": ("x - y", "x + y", lambda t, x, y: (x - y, x + y)),
        "rotate": ("-y", "x", lambda t, x, y: (-y, x)),
        "product": ("x - 0.5*x*y", "-y + 0.1*x*y",
                    lambda t, x, y: (x - 0.5 * x * y, -y + 0.1 * x * y)),
    }[kind]
    x0 = rng.choice([1.0, 2.0])
    y0 = rng.choice([0.5, 1.0])
    T0 = rng.choice([0.0, 0.5])
    T1 = T0 + rng.choice([1.0, 2.0])
    h = 0.05

    r = _topic(engine, "system_rk4", f=fs[0], g=fs[1], x0=x0, y0=y0,
               t0=T0, T=T1, h=h)
    _assert_checks(r)
    text = r["solution"]["plain"]
    match = re.search(r"x\(([-0-9.eE+]+)\) = ([-0-9.eE+]+),  "
                      r"y\(([-0-9.eE+]+)\) = ([-0-9.eE+]+)", text)
    assert match, text
    gx, gy = float(match.group(2)), float(match.group(4))

    steps = int(round((T1 - T0) / h))
    step = (T1 - T0) / steps
    t, x, y = T0, x0, y0
    rate = fs[2]
    for _ in range(steps):
        k1 = rate(t, x, y)
        k2 = rate(t + step / 2, x + step * k1[0] / 2, y + step * k1[1] / 2)
        k3 = rate(t + step / 2, x + step * k2[0] / 2, y + step * k2[1] / 2)
        k4 = rate(t + step, x + step * k3[0], y + step * k3[1])
        x += step * (k1[0] + 2 * k2[0] + 2 * k3[0] + k4[0]) / 6
        y += step * (k1[1] + 2 * k2[1] + 2 * k3[1] + k4[1]) / 6
        t += step
    assert abs(gx - x) <= 1e-6 * (1 + abs(x)), f"x(T) {gx} vs {x}"
    assert abs(gy - y) <= 1e-6 * (1 + abs(y)), f"y(T) {gy} vs {y}"


def check_ode_stiff(engine: Engine, rng: random.Random) -> None:
    rate = rng.choice([-50.0, -20.0, -100.0])
    f_text = f"{rate}*(y - cos(x))"
    x0 = 0.0
    y0 = rng.choice([0.0, 0.5, 1.0])
    xend = rng.choice([0.5, 1.0])
    h = 0.05

    r = _topic(engine, "ode_stiff", f=f_text, x0=x0, y0=y0, xend=xend, h=h)
    _assert_checks(r)
    # Independent implicit Euler with a fixed-point/Newton solve.
    steps = int(round((xend - x0) / h))
    x, y = x0, y0
    for i in range(steps):
        xn = x0 + (i + 1) * h
        z = y
        for _ in range(60):
            fz = rate * (z - math.cos(xn))
            dz = (z - y - h * fz) / (1 - h * rate)
            z -= dz
            if abs(dz) < 1e-14:
                break
        y = z
        x = xn
    assert _close(r["numeric_value"], y, 1e-7), \
        f"implicit Euler: {r['numeric_value']} vs {y}"


# ------------------------------------------------------------------ models, part 2
def check_spring_mass(engine: Engine, rng: random.Random) -> None:
    m = rng.choice([1.0, 2.0])
    c = rng.choice([0.0, 0.5, 2.0])
    k = rng.choice([1.0, 4.0])
    f0 = rng.choice([0.0, 2.0])
    w = rng.choice([1.0, 3.0])
    y0 = rng.choice([0.0, 1.0])
    v0 = rng.choice([0.0, 2.0])

    r = _topic(engine, "spring_mass", m=m, c=c, k=k, f0=f0, w=w, y0=y0, v0=v0)
    _assert_checks(r)
    y = _field(r, "solution")
    assert y is not None, "no solution"
    residual = m * sympy.diff(y, T, 2) + c * sympy.diff(y, T) + k * y - \
        f0 * sympy.cos(w * T)
    worst = max(abs(_value(residual, {T: t0})) for t0 in (0.13, 0.71, 1.37))
    assert worst < 2e-4, f"max residual = {worst}"
    # The printed coefficients carry six significant digits, so the
    # reconstructed initial values are good to a few 1e-6.
    assert _close(_value(y, {T: 0}), y0, 5e-5), "y(0) does not match"
    assert _close(_value(sympy.diff(y, T), {T: 0}), v0, 5e-4), "y'(0) does not match"


def check_circuit(engine: Engine, rng: random.Random) -> None:
    m = rng.choice([1.0, 2.0])
    c = rng.choice([0.0, 0.5, 2.0])
    k = rng.choice([1.0, 4.0])
    f0 = rng.choice([0.0, 2.0])
    w = rng.choice([1.0, 3.0])
    y0 = rng.choice([0.0, 1.0])
    v0 = rng.choice([0.0, 2.0])

    r = _topic(engine, "circuit", m=m, c=c, k=k, f0=f0, w=w, y0=y0, v0=v0)
    _assert_checks(r)
    y = _field(r, "solution")
    assert y is not None, "no solution"
    residual = m * sympy.diff(y, T, 2) + c * sympy.diff(y, T) + k * y - \
        f0 * sympy.cos(w * T)
    worst = max(abs(_value(residual, {T: t0})) for t0 in (0.13, 0.71, 1.37))
    assert worst < 2e-4, f"max residual = {worst}"
    assert _close(_value(y, {T: 0}), y0, 5e-5), "q(0) does not match"
    assert _close(_value(sympy.diff(y, T), {T: 0}), v0, 5e-4), "q'(0) does not match"


# ------------------------------------------------------------------ modules not covered above
def _table(response: dict, header: str):
    """Rows of a tab-separated functions entry that starts with `header`."""
    entry = next((t for t in response.get("functions") or []
                  if t.startswith(header)), None)
    assert entry, f"no table starting with {header!r}"
    return [line.split("\t") for line in entry.strip().splitlines()[1:]]


def _vector(text: str):
    """Turn the engine's `[1, 0]*exp(3*t)` into a SymPy column vector."""
    body = re.sub(r"\[([^\[\]]*)\]",
                  lambda m: "Matrix([" + m.group(1) + "])", text)
    body = body.replace("^", "**")
    body = re.sub(r"(?<![A-Za-z_])e(?![A-Za-z_])", "E", body)
    return sympy.sympify(body, locals=LOCALS)


def check_bvp_nonhomogeneous(engine: Engine, rng: random.Random) -> None:
    p_text = rng.choice(["1", "2"])
    q_text = rng.choice(["0", "1"])
    f_text, f = rng.choice([("1", sympy.Integer(1)), ("x", X), ("6*x", 6 * X)])
    L = 1.0
    r = _topic(engine, "bvp_nonhomogeneous", p=p_text, q=q_text, f=f_text,
               a=0, b=L, alpha=0, beta=0, N=60)
    _assert_checks(r)
    pv = float(sympy.sympify(p_text))
    qv = float(sympy.sympify(q_text))

    rows = re.findall(r"c_(\d+) = (\S+)  \(lambda = (\S+)\)",
                      next(t for t in r["functions"]
                           if t.startswith("eigenfunction coefficients")))
    assert rows, "no eigenfunction coefficients"
    total = sympy.Integer(0)
    for n_text, c_text, lam_text in rows:
        n = int(n_text)
        c = float(c_text)
        lam = float(lam_text)
        # The eigenfunctions are normalised: phi_n = sqrt(2/L) sin(n pi x/L).
        # The eigenvalues come from a finite-difference solve, so mode n carries
        # an O((n pi h)^2) error; the tolerance grows with n accordingly.
        want_lam = (n * math.pi / L) ** 2 * pv + qv
        lam_tol = 0.004 * n * n / 9
        assert abs(lam - want_lam) <= lam_tol * want_lam, \
            f"lambda_{n} = {lam}, expected {want_lam}"
        basis = sympy.sqrt(sympy.Rational(2) / sympy.Integer(int(L))) * \
            sympy.sin(n * sympy.pi * X / L)
        f_n = sympy.integrate(f * basis, (X, 0, L))
        want_c = float(sympy.N(f_n)) / want_lam
        assert abs(c - want_c) <= 1e-4 * (1 + abs(want_c)), \
            f"c_{n} = {c}, expected f_n/lambda_n = {want_c}"
        total += c * basis

    Y = sympy.Function("y")
    # dsolve's default hint recurses forever when the y term is absent, so
    # name the variation-of-parameters hint.
    exact = sympy.dsolve(
        sympy.Eq(-pv * sympy.diff(Y(X), X, 2) + qv * Y(X), f), Y(X),
        ics={Y(0): 0, Y(1): 0},
        hint="nth_linear_constant_coeff_variation_of_parameters")
    for x0 in (0.23, 0.5, 0.81):
        got = _value(total, {X: x0})
        want = _value(exact.rhs, {X: x0})
        assert abs(got - want) <= 2e-3 * (1 + abs(want)), \
            f"y({x0}) = {got}, exact {want}"


def check_heat_derivation(engine: Engine, rng: random.Random) -> None:
    L = rng.choice([1, 2])
    alpha = rng.choice([1, 2])
    N = rng.choice([5, 6])
    kind = rng.choice(["bump", "sine", "x"])
    f_text, f = {
        "bump": (f"x*({L} - x)", X * (L - X)),
        "sine": (f"sin(pi*x/{L})", sympy.sin(sympy.pi * X / L)),
        "x": ("x", X),
    }[kind]
    r = _topic(engine, "heat_derivation", f=f_text, L=L, alpha=alpha, N=N)
    _assert_checks(r)
    rows = _table(r, "n\tlambda_n\tb_n\tdecay rate")
    assert len(rows) == N, f"{len(rows)} rows for N = {N}"
    total = sympy.Integer(0)
    for row in rows:
        n = int(row[0])
        lam = float(row[1])
        b = float(row[2])
        decay = float(row[3])
        want_lam = (n * math.pi / L) ** 2
        want_decay = alpha ** 2 * want_lam
        basis = sympy.sin(n * sympy.pi * X / L)
        want_b = float(sympy.N(2 * sympy.integrate(f * basis, (X, 0, L)) / L))
        assert abs(lam - want_lam) <= 1e-4 * want_lam, \
            f"lambda_{n} = {lam}, expected {want_lam}"
        assert abs(decay - want_decay) <= 1e-4 * want_decay, \
            f"decay_{n} = {decay}, expected {want_decay}"
        assert abs(b - want_b) <= 1e-4 * (1 + abs(want_b)), \
            f"b_{n} = {b}, expected {want_b}"
        total += b * basis * sympy.exp(-alpha ** 2 * want_lam * T)
    # The reconstructed series satisfies the heat equation and the data.
    residual = sympy.diff(total, T) - alpha ** 2 * sympy.diff(total, X, 2)
    worst = max(abs(_value(residual, {X: x0, T: t0}))
                for x0 in (0.17 * L, 0.43 * L) for t0 in (0.2, 0.9))
    assert worst < 1e-9, f"max |u_t - alpha^2 u_xx| = {worst}"
    # A profile whose odd extension jumps at the ends rings near x = 0 and
    # x = L, so compare in the interior and allow the Gibbs error of a
    # five-term partial sum.
    for x0 in (0.3 * L, 0.5 * L, 0.7 * L):
        assert abs(_value(total.subs(T, 0), {X: x0}) -
                   float(sympy.N(f.subs(X, x0)))) < 0.2, \
            "the truncated series does not reproduce f at t = 0"


def check_integration_techniques(engine: Engine, rng: random.Random) -> None:
    f_text, f = rng.choice([
        ("x*exp(x)", X * sympy.exp(X)),
        ("x*cos(x)", X * sympy.cos(X)),
        ("exp(x)*sin(x)", sympy.exp(X) * sympy.sin(X)),
        ("2*x/(x^2 + 1)", 2 * X / (X ** 2 + 1)),
        ("x^2*ln(x)", X ** 2 * sympy.log(X)),
    ])
    # ln(x) is singular at 0, so an interval starting there would need the
    # limit of the antiderivative rather than a substitution.
    a, b = (1, 2) if "ln(" in f_text else rng.choice([(0, 1), (1, 2)])
    r = _topic(engine, "integration_techniques", f=f_text, a=a, b=b)
    _assert_checks(r)
    F = _field(r, "solution")
    assert F is not None, "no antiderivative"
    residual = sympy.simplify(sympy.diff(F, X) - f)
    assert residual == 0, f"d/dx of {F} is not {f}: {residual}"
    quad = float(mpmath.quad(sympy.lambdify(X, f, "mpmath"), [a, b]))
    exact = float(sympy.N(F.subs(X, b) - F.subs(X, a)))
    assert abs(exact - quad) <= 1e-6 * (1 + abs(quad)), \
        f"F(b) - F(a) = {exact}, quadrature {quad}"


def _rk4_2d(fn, x0, y0, tmax, h):
    steps = int(round(tmax / h))
    ts = np.empty(steps + 1)
    xs = np.empty(steps + 1)
    ys = np.empty(steps + 1)
    x, y, t = x0, y0, 0.0
    ts[0], xs[0], ys[0] = t, x, y
    for i in range(steps):
        k1x, k1y = fn(t, x, y)
        k2x, k2y = fn(t + h / 2, x + h * k1x / 2, y + h * k1y / 2)
        k3x, k3y = fn(t + h / 2, x + h * k2x / 2, y + h * k2y / 2)
        k4x, k4y = fn(t + h, x + h * k3x, y + h * k3y)
        x += h * (k1x + 2 * k2x + 2 * k3x + k4x) / 6
        y += h * (k1y + 2 * k2y + 2 * k3y + k4y) / 6
        t += h
        ts[i + 1], xs[i + 1], ys[i + 1] = t, x, y
    return ts, xs, ys


def check_limit_cycle(engine: Engine, rng: random.Random) -> None:
    mu = rng.choice([1.0, 2.0])
    x0 = rng.choice([2.0, 2.5])
    r = _topic(engine, "limit_cycle", f="y",
               g=f"{mu}*(1 - x^2)*y - x", x0=x0, y0=0.0, tmax=60.0, h=0.005)
    _assert_checks(r)
    reported = float(re.search(r"period ~ ([0-9.eE+-]+)",
                               r["solution"]["plain"]).group(1))
    assert reported > 0.0, "period is not positive"

    fx = sympy.lambdify((T, X, Y), Y, "numpy")
    fg = sympy.lambdify((T, X, Y), mu * (1 - X ** 2) * Y - X, "numpy")
    ts, xs, ys = _rk4_2d(lambda t, x, y: (fx(t, x, y), fg(t, x, y)),
                         x0, 0.0, 60.0, 0.005)
    # Upward crossings of y = 0 with x < 0, linearly interpolated.
    crossings = []
    for i in range(1, len(ts)):
        if ys[i - 1] < 0.0 <= ys[i] and xs[i] < 0.0:
            frac = -ys[i - 1] / (ys[i] - ys[i - 1])
            crossings.append(ts[i - 1] + frac * 0.005)
    assert len(crossings) >= 3, f"only {len(crossings)} crossings in 60 time units"
    measured = crossings[-1] - crossings[-2]
    assert abs(measured - reported) <= 0.03 * reported, \
        f"period {reported} vs measured {measured}"


def check_chaos_attractor(engine: Engine, rng: random.Random) -> None:
    tmax = rng.choice([30.0, 40.0])
    r = _topic(engine, "chaos_attractor", system="lorenz", x0=1.0, y0=1.0,
               z0=1.0, tmax=tmax, h=0.005)
    _assert_checks(r)
    reported = float(re.search(r"lambda_max ~ ([0-9.eE+-]+)",
                               r["solution"]["plain"]).group(1))
    assert reported > 0.0, "the largest exponent is not positive"

    # Benettin: integrate the trajectory and a tangent vector, renormalising
    # every unit of time, and average the logarithms of the growth factors.
    sigma, rho, beta = 10.0, 28.0, 8.0 / 3.0
    state = np.array([1.0, 1.0, 1.0])
    tangent = np.array([1.0, 0.0, 0.0])
    h = 0.005
    total = 0.0
    count = 0

    def deriv(s):
        x, y, z = s
        return np.array([sigma * (y - x), x * (rho - z) - y, x * y - beta * z])

    def tangent_deriv(s, v):
        x, y, z = s
        jac = np.array([[-sigma, sigma, 0.0],
                        [rho - z, -1.0, -x],
                        [y, x, -beta]])
        return jac @ v

    elapsed = 0.0
    cumulative = []
    while elapsed < tmax:
        for _ in range(int(1.0 / h)):
            k1 = deriv(state)
            l1 = tangent_deriv(state, tangent)
            k2 = deriv(state + h * k1 / 2)
            l2 = tangent_deriv(state + h * k1 / 2, tangent + h * l1 / 2)
            k3 = deriv(state + h * k2 / 2)
            l3 = tangent_deriv(state + h * k2 / 2, tangent + h * l2 / 2)
            k4 = deriv(state + h * k3)
            l4 = tangent_deriv(state + h * k3, tangent + h * l3)
            state = state + h * (k1 + 2 * k2 + 2 * k3 + k4) / 6
            tangent = tangent + h * (l1 + 2 * l2 + 2 * l3 + l4) / 6
            elapsed += h
        norm = float(np.linalg.norm(tangent))
        total += math.log(norm)
        count += 1
        cumulative.append((elapsed, total))
        tangent = tangent / norm
    # The workbench reports the slope of the second half of the cumulative
    # logarithmic growth: the first half still carries the transient.
    mid = len(cumulative) // 2
    t_mid, log_mid = cumulative[mid]
    t_end, log_end = cumulative[-1]
    measured = (log_end - log_mid) / (t_end - t_mid)
    assert abs(measured - reported) <= 0.12 * max(1.0, abs(reported)), \
        f"lambda_max {reported} vs measured {measured}"


def check_matrix_eigen(engine: Engine, rng: random.Random) -> None:
    while True:
        a, b, c, d = (rng.randint(-4, 4) for _ in range(4))
        A = sympy.Matrix([[a, b], [c, d]])
        values = A.eigenvals()
        if len(values) == 2 and all(v.is_real for v in values):
            break
    r = _topic(engine, "matrix_eigen", matrix=f"{a}, {b}; {c}, {d}")
    _assert_checks(r)
    text = r["solution"]["plain"]
    found = []
    for piece in re.findall(r"λ\d+ = ([^,]+)", text):
        # Irrational eigenvalues are printed exactly:  (-3·√5 − 1)/2.
        cleaned = (piece.replace("·", "*").replace("−", "-").replace(" ", ""))
        cleaned = re.sub(r"√(\d+)", r"sqrt(\1)", cleaned)
        found.append(float(sympy.N(_expr(cleaned))))
    found.sort()
    want = sorted(float(v) for v in values)
    assert len(found) == 2, r["solution"]["plain"]
    for got, expected in zip(found, want):
        assert abs(got - expected) <= 1e-5 * (1 + abs(expected)), \
            f"eigenvalue {got}, expected {expected}"


def check_ode_linear(engine: Engine, rng: random.Random) -> None:
    while True:
        a = rng.choice([1, 2])
        b = rng.randint(-3, 3)
        c = rng.randint(-3, 3)
        if c == 0:
            continue
        roots = sympy.solve(a * X ** 2 + b * X + c, X)
        # Keep the cases the engine prints exactly: integer or integer-part
        # complex roots.
        if all(complex(sympy.N(v)).imag != 0 or float(sympy.N(v)).is_integer()
               for v in roots):
            break
    r = _topic(engine, "ode_linear", coeffs=f"{a},{b},{c}")
    _assert_checks(r)
    solution = _field(r, "solution")
    assert solution is not None, "no solution"
    for pick in ((1, 0), (0, 1)):
        y = solution.subs({sympy.Symbol("C_1"): pick[0],
                           sympy.Symbol("C_2"): pick[1]})
        residual = a * sympy.diff(y, X, 2) + b * sympy.diff(y, X) + c * y
        for x0 in (0.37, 1.13):
            value = abs(_value(residual, {X: x0}))
            scale = 1 + abs(_value(sympy.diff(y, X, 2), {X: x0})) + \
                abs(_value(y, {X: x0}))
            assert value < 1e-4 * scale, \
                f"basis {pick} residual at x={x0}: {value}"


def check_pde_separation(engine: Engine, rng: random.Random) -> None:
    A, C = rng.choice([(1, 1), (1, -1), (2, 1), (-1, 1)])
    n = rng.choice([1, 2])
    L = rng.choice([1, 2])
    r = _topic(engine, "pde_separation", A=A, C=C, L=L, n=n)
    _assert_checks(r)
    u = _field(r, "solution")
    assert u is not None, "no solution"
    residual = sympy.simplify(A * sympy.diff(u, X, 2) + C * sympy.diff(u, Y, 2))
    assert residual == 0, f"A u_xx + C u_yy = {residual}"
    for y0 in (0.31, 0.77):
        assert _close(u.subs({X: 0, Y: y0}), 0, 1e-12), "u(0,y) is not zero"
        assert _close(u.subs({X: L, Y: y0}), 0, 1e-12), "u(L,y) is not zero"


def check_series_singular_points(engine: Engine, rng: random.Random) -> None:
    case = rng.choice(["ordinary", "regular", "regular", "irregular"])
    if case == "ordinary":
        p_text, q_text, x0 = "x", "1 + x", 0
    elif case == "regular":
        p_text, q_text, x0 = rng.choice([
            ("-1/(2*x)", "(1+x)/(2*x^2)", 0),
            ("1/x", "(x-1)/x^2", 0),
            ("2/(x-1)", "1/(x-1)^2", 1),
        ])
    else:
        p_text, q_text, x0 = rng.choice([
            ("1/x^2", "1/x", 0),
            ("1/(x-1)^3", "1/(x-1)", 1),
        ])
    r = _topic(engine, "series_singular_points", p=p_text, q=q_text, x0=x0)
    _assert_checks(r)

    ps = _expr(p_text)
    qs = _expr(q_text)
    shift = X - x0
    p_finite = sympy.limit(ps, X, x0)
    q_finite = sympy.limit(qs, X, x0)
    p0 = sympy.limit(shift * ps, X, x0)
    q0 = sympy.limit(shift ** 2 * qs, X, x0)
    if p_finite.is_finite and q_finite.is_finite:
        want = "ordinary_point"
    elif p0.is_finite and q0.is_finite:
        want = "regular_singular_point"
    else:
        want = "irregular_singular_point"
    assert r["type_id"] == want, \
        f"p={p_text}, q={q_text}: {r['type_id']} instead of {want}"


def check_sturm_liouville_singular(engine: Engine, rng: random.Random) -> None:
    nu = rng.choice([0, 1, 2])
    L = rng.choice([1, 2])
    K = rng.choice([3, 4])
    r = _topic(engine, "sturm_liouville_singular", family="bessel", nu=nu,
               L=L, K=K)
    _assert_checks(r)
    rows = _table(r, "n\talpha_n\tlambda_n")
    assert len(rows) == K, f"{len(rows)} rows for K = {K}"
    for row in rows:
        n = int(row[0])
        alpha = float(row[1])
        lam = float(row[2])
        # alpha_n is the n-th zero of J_nu; the eigenvalue is (alpha_n/L)^2.
        want_alpha = float(mpmath.besseljzero(nu, n))
        want_lam = (want_alpha / L) ** 2
        assert abs(alpha - want_alpha) <= 1e-5 * (1 + want_alpha), \
            f"alpha_{n} = {alpha}, expected {want_alpha}"
        assert abs(lam - want_lam) <= 1e-4 * (1 + want_lam), \
            f"lambda_{n} = {lam}, expected {want_lam}"


def _phi_checks(phi, A, label: str) -> None:
    assert len(phi) == 2 and all(len(row) == 2 for row in phi), label
    for i in range(2):
        for j in range(2):
            assert _close(phi[i][j].subs(T, 0), 1 if i == j else 0, 1e-9), \
                f"{label}: Phi(0) is not the identity"
    t0 = 0.41
    for i in range(2):
        for j in range(2):
            lhs = sympy.diff(phi[i][j], T).subs(T, t0)
            rhs = sum(A[i][k] * phi[k][j].subs(T, t0) for k in range(2))
            assert _close(lhs, rhs, 1e-6), \
                f"{label}: Phi' = A Phi fails at ({i},{j})"


def check_system_complex_eigen(engine: Engine, rng: random.Random) -> None:
    a = rng.randint(-2, 2)
    b = rng.choice([1, 2, 3])
    A = [[a, -b], [b, a]]
    r = _topic(engine, "system_complex_eigen", matrix=f"{a}, {-b}; {b}, {a}")
    _assert_checks(r)
    phi_text = next(t for t in r["functions"] if t.startswith("Phi(t) = "))
    _phi_checks(_matrix_from_text(phi_text), A, "system_complex_eigen")


def check_system_theory(engine: Engine, rng: random.Random) -> None:
    while True:
        a, b, c, d = (rng.randint(-2, 2) for _ in range(4))
        A = [[a, b], [c, d]]
        values = sympy.Matrix(A).eigenvals()
        if len(values) == 2 and all(v.is_real for v in values):
            break
    r = _topic(engine, "system_theory", matrix=f"{a}, {b}; {c}, {d}")
    _assert_checks(r)
    phi_text = next(t for t in r["functions"] if t.startswith("Phi(t) = "))
    phi = _matrix_from_text(phi_text)
    _phi_checks(phi, A, "system_theory")
    determinant = sympy.simplify(phi[0][0] * phi[1][1] - phi[0][1] * phi[1][0])
    for t0 in (0.0, 0.63):
        assert _close(determinant.subs(T, t0), sympy.exp((a + d) * t0), 1e-9), \
            "det Phi does not equal exp(tr(A) t)"


def check_system_repeated(engine: Engine, rng: random.Random) -> None:
    lam = rng.randint(-2, 3)
    A = [[lam, 1], [0, lam]]
    r = _topic(engine, "system_repeated", matrix=f"{lam}, 1; 0, {lam}")
    _assert_checks(r)
    entry = next(t for t in r["functions"] if t.startswith("x1(t) = "))
    lines = [line for line in entry.strip().splitlines() if "=" in line]
    assert len(lines) == 2, entry
    vectors = []
    for line in lines:
        vectors.append(_vector(line.split("=", 1)[1].strip()))
    wronskian = sympy.simplify(
        vectors[0][0] * vectors[1][1] - vectors[0][1] * vectors[1][0])
    assert sympy.simplify(wronskian.subs(T, 0)) != 0, "the solutions are dependent"
    for vector in vectors:
        for i in range(2):
            lhs = sympy.diff(vector[i], T)
            rhs = sum(A[i][k] * vector[k] for k in range(2))
            for t0 in (0.0, 0.47):
                assert _close(lhs.subs(T, t0), rhs.subs(T, t0), 1e-9), \
                    "a repeated-root solution does not satisfy the system"


def check_system_nonhomogeneous(engine: Engine, rng: random.Random) -> None:
    lam1, lam2 = rng.choice([(1, 2), (2, 3), (1, 3)])
    f1_text, f1 = rng.choice([("1", sympy.Integer(1)), ("exp(t)", sympy.exp(T)),
                              ("t", T)])
    f2_text, f2 = rng.choice([("0", sympy.Integer(0)), ("1", sympy.Integer(1)),
                              ("exp(t)", sympy.exp(T))])
    A = [[lam1, 0], [0, lam2]]
    r = _topic(engine, "system_nonhomogeneous",
               matrix=f"{lam1}, 0; 0, {lam2}", f=f"{f1_text}, {f2_text}")
    _assert_checks(r)
    phi_text = next(t for t in r["functions"] if t.startswith("Phi(t) = "))
    _phi_checks(_matrix_from_text(phi_text), A, "system_nonhomogeneous")
    entry = next(t for t in r["functions"] if t.startswith("x_p1(t) = "))
    parts = dict(re.findall(r"x_p(\d)\(t\) = (.+)", entry.replace("\n", "\n")))
    assert set(parts) == {"1", "2"}, entry
    particular = [_expr(parts["1"]), _expr(parts["2"])]
    forcing = [f1, f2]
    for i in range(2):
        lhs = sympy.diff(particular[i], T)
        rhs = sum(A[i][k] * particular[k] for k in range(2)) + forcing[i]
        for t0 in (0.0, 0.37):
            assert _close(lhs.subs(T, t0), rhs.subs(T, t0), 1e-9), \
                f"x_p{i + 1} does not satisfy the system"


def check_transcendental(engine: Engine, rng: random.Random) -> None:
    f_text, f = rng.choice([
        ("exp(x)*sin(x)", sympy.exp(X) * sympy.sin(X)),
        ("x*exp(x)", X * sympy.exp(X)),
        ("sin(x)*cos(x)", sympy.sin(X) * sympy.cos(X)),
        ("x^2*ln(x)", X ** 2 * sympy.log(X)),
    ])
    # ln(x) has no Taylor expansion about 0, so that combination is refused
    # below and the expansion here is taken at a point in the domain.
    a = rng.choice([1.0, 2.0]) if "ln(" in f_text else rng.choice([0.0, 0.5])
    order = rng.choice([4, 5])

    refused = _topic(engine, "transcendental", f="x^2*ln(x)", a=0.0, N=4)
    assert not refused.get("ok"), "a Taylor expansion about 0 of x^2 ln x"
    assert refused.get("error_code") == "singular", refused.get("error_code")
    assert refused.get("error_detail"), "the refusal has no explanation"
    assert not refused.get("checks"), "a refused topic must not report checks"

    r = _topic(engine, "transcendental", f=f_text, a=a, N=order)
    _assert_checks(r)
    entry = next(t for t in r["functions"] if t.startswith("f'(x) = "))
    first = _expr(entry.split("=", 1)[1].strip())
    second = _expr(next(t for t in r["functions"]
                        if t.startswith("f''(x) = ")).split("=", 1)[1].strip())
    for t0 in (0.31, 0.77):
        assert _close(first.subs(X, t0), sympy.diff(f, X).subs(X, t0), 1e-9), \
            "f' does not match"
        assert _close(second.subs(X, t0), sympy.diff(f, X, 2).subs(X, t0), 1e-9), \
            "f'' does not match"
    integral_line = next(t for t in r["functions"]
                         if t.startswith("integral f dx = "))
    antiderivative = _expr(integral_line.split("=", 1)[1].split("+ C")[0].strip())
    assert sympy.simplify(sympy.diff(antiderivative, X) - f) == 0, \
        f"d/dx of {antiderivative} is not {f}"
    polynomial = _field(r, "solution")
    assert polynomial is not None, "no Taylor polynomial"
    for x0 in (a - 0.2, a + 0.2):
        want = sum(sympy.diff(f, X, k).subs(X, a) / sympy.factorial(k) *
                   (x0 - a) ** k for k in range(order + 1))
        assert _close(polynomial.subs(X, x0), want, 1e-9), \
            f"the Taylor polynomial is wrong at x = {x0}"


def check_wave_derivation(engine: Engine, rng: random.Random) -> None:
    L = rng.choice([1, 2])
    c = rng.choice([1, 2])
    N = rng.choice([5, 6])
    kind = rng.choice(["bump", "sine"])
    f_text, f = {
        "bump": (f"x*({L} - x)", X * (L - X)),
        "sine": (f"sin(pi*x/{L})", sympy.sin(sympy.pi * X / L)),
    }[kind]
    g_text, g = rng.choice([("0", sympy.Integer(0)), ("1", sympy.Integer(1))])
    r = _topic(engine, "wave_derivation", f=f_text, g=g_text, L=L, c=c, N=N)
    _assert_checks(r)
    rows = _table(r, "n\tmu_n\tA_n\tB_n")
    assert len(rows) == N, f"{len(rows)} rows for N = {N}"
    total = sympy.Integer(0)
    for row in rows:
        n = int(row[0])
        mu = float(row[1])
        A = float(row[2])
        B = float(row[3])
        want_mu = n * math.pi / L
        basis = sympy.sin(n * sympy.pi * X / L)
        want_A = float(sympy.N(2 * sympy.integrate(f * basis, (X, 0, L)) / L))
        want_B = float(sympy.N(2 * sympy.integrate(g * basis, (X, 0, L)) /
                               (c * want_mu * L)))
        assert abs(mu - want_mu) <= 1e-5 * want_mu, \
            f"mu_{n} = {mu}, expected {want_mu}"
        assert abs(A - want_A) <= 1e-4 * (1 + abs(want_A)), \
            f"A_{n} = {A}, expected {want_A}"
        assert abs(B - want_B) <= 1e-4 * (1 + abs(want_B)), \
            f"B_{n} = {B}, expected {want_B}"
        total += (A * sympy.cos(c * want_mu * T) +
                  B * sympy.sin(c * want_mu * T)) * basis
    residual = sympy.diff(total, T, 2) - c ** 2 * sympy.diff(total, X, 2)
    worst = max(abs(_value(residual, {X: x0, T: t0}))
                for x0 in (0.17 * L, 0.43 * L) for t0 in (0.2, 0.9))
    assert worst < 1e-9, f"max |u_tt - c^2 u_xx| = {worst}"
    for x0 in (0.21 * L, 0.43 * L, 0.77 * L):
        assert abs(_value(total.subs(T, 0), {X: x0}) -
                   float(sympy.N(f.subs(X, x0)))) < 0.05, \
            "the truncated series does not reproduce f at t = 0"


FEATURES = {
    "laplace": check_laplace,
    "inverse_laplace": check_inverse_laplace,
    "laplace_ivp": check_laplace_ivp,
    "transform_derivatives": check_transform_derivatives,
    "step_functions": check_step_functions,
    "convolution": check_convolution,
    "fourier_series": check_fourier_series,
    "fourier_convergence": check_fourier_convergence,
    "fourier_transform": check_fourier_transform,
    "heat": check_heat,
    "wave": check_wave,
    "laplace_pde": check_laplace_pde,
    "pde_classify": check_pde_classify,
    "pde_first_order": check_pde_first_order,
    "pde_characteristics": check_pde_characteristics,
    "sturm_liouville": check_sturm_liouville,
    "series_power": check_series_power,
    "special_legendre": check_special_legendre,
    "special_bessel": check_special_bessel,
    "euler_equations": check_euler_equations,
    "phase_portrait": check_phase_portrait,
    "linear_system": check_linear_system,
    "system_fundamental": check_system_fundamental,
    "critical_points": check_critical_points,
    "liapunov": check_liapunov,
    "rk4": check_rk4,
    "euler": check_euler,
    "heun": check_heun,
    "multistep": check_multistep,
    "error_convergence": check_error_convergence,
    "growth_decay": check_growth_decay,
    "cooling": check_cooling,
    "logistic": check_logistic,
    "mixing": check_mixing,
    "falling_body": check_falling_body,
    "predator_prey": check_predator_prey,
    "bvp_occurrence": check_bvp_occurrence,
    "impulse": check_impulse,
    "discontinuous_forcing": check_discontinuous_forcing,
    "fourier_even_odd": check_fourier_even_odd,
    "bvp_two_point": check_bvp_two_point,
    "local_linearization": check_local_linearization,
    "competing_species": check_competing_species,
    "series_frobenius": check_series_frobenius,
    "bessel_series": check_bessel_series,
    "orthogonal_series": check_orthogonal_series,
    "heat_other_bc": check_heat_other_bc,
    "system_rk4": check_system_rk4,
    "ode_stiff": check_ode_stiff,
    "spring_mass": check_spring_mass,
    "circuit": check_circuit,
    "bvp_nonhomogeneous": check_bvp_nonhomogeneous,
    "heat_derivation": check_heat_derivation,
    "wave_derivation": check_wave_derivation,
    "integration_techniques": check_integration_techniques,
    "limit_cycle": check_limit_cycle,
    "chaos_attractor": check_chaos_attractor,
    "matrix_eigen": check_matrix_eigen,
    "ode_linear": check_ode_linear,
    "pde_separation": check_pde_separation,
    "series_singular_points": check_series_singular_points,
    "sturm_liouville_singular": check_sturm_liouville_singular,
    "system_complex_eigen": check_system_complex_eigen,
    "system_theory": check_system_theory,
    "system_repeated": check_system_repeated,
    "system_nonhomogeneous": check_system_nonhomogeneous,
    "transcendental": check_transcendental,
}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", type=int, default=200)
    ap.add_argument("--only", default="")
    ap.add_argument("--lib", default="")
    ap.add_argument("--seed", type=int, default=20261129)
    ap.add_argument("--json", default=str(REPORT))
    args = ap.parse_args()

    engine = Engine(args.lib) if args.lib else Engine()
    names = [n.strip() for n in args.only.split(",") if n.strip()] or list(FEATURES)
    summary: dict[str, dict] = {}
    failures = 0
    started = time.time()
    for name in names:
        rng = random.Random(f"{args.seed}-{name}")
        passed = 0
        problems: list[str] = []
        began = time.time()
        for _ in range(args.cases):
            old = signal.signal(signal.SIGALRM, _alarm)
            signal.setitimer(signal.ITIMER_REAL, 60.0)
            try:
                FEATURES[name](engine, rng)
                passed += 1
            except _Timeout:
                if len(problems) < 8:
                    problems.append(
                        f"verification timeout | {json.dumps(engine.last_request)}")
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
                         "seconds": round(seconds, 1),
                         "rate": passed / args.cases if args.cases else 0.0,
                         "problems": problems}
        rate = 100.0 * passed / args.cases if args.cases else 0.0
        print(f"{name:<24} {passed:>5}/{args.cases:<5} {rate:7.2f}% "
              f"{seconds:7.1f}s", flush=True)
        for problem in problems:
            print(f"    ! {problem}", flush=True)

    wall = time.time() - started
    report = {"seed": args.seed, "cases_per_feature": args.cases,
              "wall_seconds": round(wall, 1), "failures": failures,
              "features": summary}
    out = pathlib.Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=1) + "\n")
    print(f"wrote {args.json}")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())

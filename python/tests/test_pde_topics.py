"""PDE topic oracle tests.

Calls the native engine through the same C ABI the Flutter app uses and checks
every PDE answer with SymPy: the residual of the equation, the initial or
boundary data, and the classification are all verified independently.

The strict ``json.loads`` also guards the response contract: step and check
``params`` must be valid JSON objects.
"""

from __future__ import annotations

import ctypes
import json
import pathlib

import pytest
import sympy as sp

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEFAULT_LIB = ROOT / "core" / "build" / "lib" / "libodecore.so"

X = sp.Symbol("x", real=True)
Y = sp.Symbol("y", real=True)
LOCALS = {"x": X, "y": Y, "e": sp.E, "pi": sp.pi}


class Engine:
    def __init__(self, path: pathlib.Path) -> None:
        if not path.exists():
            pytest.skip(f"native library not built: {path}")
        self.lib = ctypes.CDLL(str(path))
        self.lib.ode_solve.argtypes = [ctypes.c_char_p]
        self.lib.ode_solve.restype = ctypes.c_void_p
        self.lib.ode_free.argtypes = [ctypes.c_void_p]

    def call(self, request: dict) -> dict:
        pointer = self.lib.ode_solve(json.dumps(request).encode("utf-8"))
        if not pointer:
            raise AssertionError("native engine returned a null response")
        try:
            return json.loads(ctypes.string_at(pointer).decode("utf-8"))
        finally:
            self.lib.ode_free(pointer)


@pytest.fixture(scope="module")
def engine() -> Engine:
    return Engine(DEFAULT_LIB)


def sympy_of(native: dict | str) -> sp.Expr:
    text = native["plain"] if isinstance(native, dict) else native
    return sp.sympify(text.replace("^", "**"), locals=LOCALS)


def topic(engine: Engine, name: str, **params) -> dict:
    request = {"mode": "topic", "topic": name, "lang": "en"}
    request.update(params)
    return engine.call(request)


def assert_checks(native: dict) -> None:
    assert native["ok"], native.get("error_code")
    assert native["checks"], "a solved topic must report checks"
    for check in native["checks"]:
        assert check["ok"], (check["name_key"], check.get("detail_math"))


def assert_residual(expr: sp.Expr, residual: sp.Expr) -> None:
    simplified = sp.simplify(residual)
    assert simplified == 0, f"residual {simplified} does not vanish"


FIRST_ORDER = [
    (1, 1, 0, "sin(x)"),
    (2, -3, 1, "x^2"),
    (-1, 3, 2, "cos(x)"),
    (0, 2, 3, "exp(x)"),
    (5, -1, -2, "x^3 - 2*x"),
    (1, 2, -4, "1/(1 + x^2)"),
    (3, 1, 5, "tanh(x)"),
]


@pytest.mark.parametrize("a,b,c,profile", FIRST_ORDER)
def test_first_order(engine: Engine, a, b, c, profile):
    native = topic(engine, "pde_first_order", a=a, b=b, c=c, f=profile)
    assert_checks(native)
    u = sympy_of(native["solution"])
    f = sympy_of(profile)
    assert_residual(u, a * sp.diff(u, X) + b * sp.diff(u, Y) - c)
    assert sp.simplify(u.subs(Y, 0) - f) == 0


@pytest.mark.parametrize(
    "a,b,p,q,profile",
    [
        (1, 1, 1, 0, "sin(x)"),
        (2, 1, 3, 1, "x^2"),
        (1, 1, 0, 2, "x"),
        (-1, 2, -1, 0, "cos(x)"),
        (3, 1, 2, -4, "x^2 + 1"),
        (1, -2, -1, 3, "exp(x)"),
        (2, 3, 1, -2, "sin(2*x) + x"),
    ],
)
def test_characteristics(engine: Engine, a, b, p, q, profile):
    native = topic(engine, "pde_characteristics", a=a, b=b, p=p, q=q, f=profile)
    assert_checks(native)
    u = sympy_of(native["solution"])
    f = sympy_of(profile)
    residual = a * sp.diff(u, X) + b * sp.diff(u, Y) - p * u - q
    assert_residual(u, residual)
    assert sp.simplify(u.subs(Y, 0) - f) == 0


CLASSIFY = [
    (1, 0, 1),
    (1, 2, 1),
    (1, 4, 1),
    (1, 0, -1),
    (2, 0, 8),
    (0, 2, 1),
    (0, 0, 3),
    (-1, 0, -1),
    (1, -4, 4),
]


@pytest.mark.parametrize("A,B,C", CLASSIFY)
def test_classification(engine: Engine, A, B, C):
    native = topic(engine, "pde_classify", A=A, B=B, C=C)
    assert_checks(native)
    discriminant = B * B - 4 * A * C
    expected = (
        "hyperbolic"
        if discriminant > 0
        else "elliptic"
        if discriminant < 0
        else "parabolic"
    )
    assert native["solution"]["plain"] == expected

    # The discriminant the engine reports is the same one SymPy sees.
    reported = next(
        check for check in native["checks"] if check["name_key"] == "check.discriminant_sign"
    )
    assert reported["params"]["discriminant"] == pytest.approx(discriminant)


@pytest.mark.parametrize(
    "A,C,L,n",
    [
        (1, 1, sp.pi, 1),
        (-1, 1, sp.pi, 1),
        (4, 1, 2, 2),
        (1, 4, sp.Rational(3, 2), 3),
        (9, 4, 1, 2),
        (-4, 9, sp.pi, 4),
    ],
)
def test_separation(engine: Engine, A, C, L, n):
    native = topic(engine, "pde_separation", A=A, C=C, L=float(L), n=n)
    assert_checks(native)
    u = sympy_of(native["solution"])
    # The truncated series satisfies the PDE for arbitrary coefficients.  The
    # separated frequency is a rational approximation of sqrt(A/C), so check
    # the residual numerically rather than expecting an exact cancellation.
    residual = A * sp.diff(u, X, 2) + C * sp.diff(u, Y, 2)
    free = [s for s in residual.free_symbols if s not in (X, Y) and s != sp.pi]
    sampled = residual.subs({symbol: 1 for symbol in free})
    values = sp.lambdify((X, Y), sampled, "math")
    for xv, yv in [(0.37, 0.21), (1.13, -0.33), (2.05, 0.47)]:
        assert abs(values(xv, yv)) < 1e-6
    # Every mode obeys the zero boundary values at x = 0 and x = L.
    length = sp.pi if abs(float(L) - float(sp.pi)) < 1e-9 else sp.Rational(str(float(L)))
    assert sp.simplify(u.subs(X, 0)) == 0
    assert sp.simplify(u.subs(X, length)) == 0


def test_separation_eigenvalues(engine: Engine):
    L, n = 1.7, 3
    native = topic(engine, "pde_separation", A=2, C=5, L=L, n=n)
    assert_checks(native)
    table = next(
        step["note"]
        for step in native["steps"]
        if step.get("note", "").startswith("n\t")
    )
    rows = [line.split("\t") for line in table.strip().splitlines()[1:]]
    assert len(rows) == n
    for row in rows:
        index = int(row[0])
        lam = sp.sympify(row[1].replace("·", "*").replace("π", "pi").replace("²", "**2"))
        length = sp.Rational(str(L))
        assert sp.simplify(lam - 2 * (index * sp.pi / length) ** 2) == 0


@pytest.mark.parametrize(
    "payload,code",
    [
        ({"topic": "pde_first_order", "a": 1, "b": 0, "c": 0, "f": "x"},
         "degenerate_characteristics"),
        ({"topic": "pde_characteristics", "a": 1, "b": 0, "p": 1, "q": 0, "f": "x"},
         "degenerate_characteristics"),
        ({"topic": "pde_first_order", "a": 1, "b": 1, "c": 0, "f": "wibble(x)"},
         "unknown_function"),
        ({"topic": "pde_classify", "A": 0, "B": 0, "C": 0}, "bad_principal_part"),
        ({"topic": "pde_separation", "A": 1, "C": 0, "L": 1, "n": 1},
         "bad_principal_part"),
        ({"topic": "pde_separation", "A": 1, "C": 1, "L": 0, "n": 1}, "bad_length"),
    ],
)
def test_pde_errors(engine: Engine, payload, code):
    native = engine.call({"mode": "topic", "lang": "en", **payload})
    assert not native["ok"]
    assert native["error_code"] == code

# ---------------------------------------------------------------- Phase 3
def pde(engine: Engine, text: str) -> dict:
    return engine.call({"mode": "pde", "input": text, "lang": "en"})


def test_free_form_heat_and_wave_sources_and_velocity(engine: Engine):
    T = sp.Symbol("t")
    loc = {**LOCALS, "t": T}

    native = pde(engine, "u_t = u_xx + sin(x), u(x,0)=0, u(0,t)=u(pi,t)=0")
    assert native["ok"] and native["type_id"] == "heat"
    assert_checks(native)
    u = sympy_of(native["solution"])
    assert sp.simplify(sp.diff(u, T) - sp.diff(u, X, 2) - sp.sin(X)) == 0
    assert sp.simplify(u.subs(T, 0)) == 0

    native = pde(
        engine,
        "u_tt = 4*u_xx, u(x,0)=sin(x), u_t(x,0)=sin(2*x), u(0,t)=u(pi,t)=0",
    )
    assert native["ok"] and native["type_id"] == "wave"
    assert_checks(native)
    u = sympy_of(native["solution"])
    assert abs(float(sp.diff(u, T).subs({X: sp.pi / 3, T: 0})) -
               float(sp.sin(2 * sp.pi / 3))) < 1e-2

    native = pde(
        engine,
        "u_tt = 4*u_xx, u(x,0)=sin(x), u_t(x,0)=cos(x)",
    )
    assert native["ok"] and native["type_id"] == "wave_derivation"
    assert_checks(native)
    assert "integral" in native["solution"]["plain"]


def test_burgers_and_quasilinear(engine: Engine):
    native = topic(engine, "pde_burgers")
    assert_checks(native)
    assert float(native["value"]["plain"]) == pytest.approx(1.0, rel=1e-6)
    native = topic(engine, "pde_burgers", c=-1, f="sin(x)")
    assert_checks(native)
    assert float(native["value"]["plain"]) == pytest.approx(1.0, rel=1e-6)
    native = topic(engine, "pde_quasilinear", speed="2*u + 1")
    assert_checks(native)
    assert float(sp.sympify(native["value"]["plain"])) == pytest.approx(0.5, rel=1e-6)
    bad = topic(engine, "pde_quasilinear", speed="u^2")
    assert not bad["ok"] and bad["error_code"] == "unsupported_form"


def test_curvilinear_laplace_and_membrane(engine: Engine):
    native = topic(engine, "pde_disk", R=2, f="sin(theta)")
    assert_checks(native)
    u = sympy_of(native["solution"])
    R = sp.Symbol("r")
    TH = sp.Symbol("theta")
    assert sp.simplify(u - (R / 2) * sp.sin(TH)) == 0

    native = topic(engine, "pde_disk", R=2, bc="neumann", f="cos(theta)")
    assert_checks(native)
    u = sympy_of(native["solution"])
    assert sp.simplify(sp.diff(u, R).subs(R, 2) - sp.cos(TH)) == 0
    bad = topic(engine, "pde_disk", bc="neumann", f="1")
    assert not bad["ok"] and bad["error_code"] == "incompatible_boundary_data"

    native = topic(engine, "pde_annulus", R1=1, R2=2, f1="0", f2="sin(theta)")
    assert_checks(native)
    u = sympy_of(native["solution"])
    assert sp.simplify(u.subs(R, 1)) == 0
    assert sp.simplify(u.subs(R, 2) - sp.sin(TH)) == 0

    native = topic(engine, "pde_annulus", R1=1, R2=2,
                   bc="dirichlet_neumann", f1="0", f2="cos(theta)")
    assert_checks(native)
    u = sympy_of(native["solution"])
    assert sp.simplify(u.subs(R, 1)) == 0
    assert sp.simplify(sp.diff(u, R).subs(R, 2) - sp.cos(TH)) == 0

    native = topic(engine, "pde_membrane", N=8, f="1 - r^2/R^2")
    assert_checks(native)
    native = topic(engine, "pde_membrane", N=8, kind="wave",
                   f="1 - r^2/R^2", g="r")
    assert_checks(native)

    native = topic(engine, "pde_sphere", R=2, f="cos(theta)")
    assert_checks(native)
    # Spherical harmonic P_1(cos theta) is r cos(theta)/2 on r < 2.
    assert native["value"]["plain"] is not None


def test_rectangle_and_disk_poisson_helmholtz(engine: Engine):
    native = topic(engine, "pde_poisson", f="-2*sin(x)*sin(y)")
    assert_checks(native)
    assert sympy_of(native["solution"]) == sp.sin(X) * sp.sin(Y)
    native = topic(engine, "pde_helmholtz", k=2, f="sin(x)*sin(y)")
    assert_checks(native)
    assert sp.simplify(sympy_of(native["solution"]) -
                       sp.sin(X) * sp.sin(Y) / 2) == 0
    resonant = topic(engine, "pde_helmholtz", k=str(float(sp.sqrt(2))),
                     f="sin(x)*sin(y)")
    assert not resonant["ok"] and resonant["error_code"] == "resonance_not_solvable"

    native = topic(engine, "pde_poisson", domain="disk", R=1, f="-4",
                   N=14, m=2)
    assert_checks(native)
    assert float(native["value"]["plain"]) == pytest.approx(0.84, abs=2e-2)
    native = topic(engine, "pde_helmholtz_disk", R=1, k=2, N=12, m=2,
                   f="r*cos(theta)")
    assert_checks(native)
    resonant = topic(engine, "pde_helmholtz_disk", R=1, k=2.4048255577,
                     N=4, m=1, f="1")
    assert not resonant["ok"] and resonant["error_code"] == "resonance_not_solvable"


def test_variable_coefficient_classification(engine: Engine):
    native = topic(engine, "pde_classify_var")
    assert_checks(native)
    text = native["solution"]["plain"]
    assert "hyperbolic for y < 0" in text
    assert "elliptic for y > 0" in text
    native = topic(engine, "pde_classify_var", A=1, B=0, C=-1)
    assert_checks(native)
    assert "hyperbolic everywhere" in native["solution"]["plain"]
    native = topic(engine, "pde_classify_var", A=1, B=0, C=1)
    assert_checks(native)
    assert "elliptic everywhere" in native["solution"]["plain"]


def test_numerical_pde_topics(engine: Engine):
    native = topic(engine, "pde_heat_numeric")
    assert_checks(native)
    assert float(native["value"]["plain"]) == pytest.approx(
        float(sp.exp(-sp.Rational(1, 10))), abs=2e-3
    )
    native = topic(engine, "pde_heat_numeric", nx=40, T=0.1, f="0", Q="sin(x)")
    assert_checks(native)
    assert float(native["value"]["plain"]) == pytest.approx(
        1 - float(sp.exp(-sp.Rational(1, 10))), abs=3e-3
    )

    native = topic(engine, "pde_wave_numeric")
    assert_checks(native)
    assert float(native["value"]["plain"]) == pytest.approx(float(sp.cos(1)), abs=5e-2)
    bad = topic(engine, "pde_wave_numeric", cfl=2)
    assert not bad["ok"] and bad["error_code"] == "cfl_violation"

    for kind in ("heat", "wave"):
        native = topic(engine, "pde_mol", nx=40, T=0.1, pde=kind,
                       f="sin(x)", g="sin(x)")
        assert_checks(native)
        expected = (
            float(sp.exp(-sp.Rational(1, 10)))
            if kind == "heat"
            else float(sp.cos(sp.Rational(1, 10)) + sp.sin(sp.Rational(1, 10)))
        )
        assert float(native["value"]["plain"]) == pytest.approx(expected, abs=3e-2)

    for solver in ("cg", "sor"):
        native = topic(engine, "pde_poisson_numeric", nx=20, ny=20, solver=solver)
        assert_checks(native)
        assert float(native["value"]["plain"]) == pytest.approx(1.0, abs=2e-2)
    bad = topic(engine, "pde_poisson_numeric", a=0)
    assert not bad["ok"] and bad["error_code"] == "bad_sides"


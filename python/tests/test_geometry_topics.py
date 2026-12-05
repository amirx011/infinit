"""Oracle tests for the foundational geometry workbenches.

The native engine is called through the same C ABI the app uses.  The two-line
workbench is checked against SymPy, and the 2D scene is checked for the exact
primitives the Flutter painter consumes.
"""

from __future__ import annotations

import ctypes
import json
import pathlib

import pytest
import sympy as sp

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEFAULT_LIB = ROOT / "core" / "build" / "lib" / "libodecore.so"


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


def topic(engine: Engine, name: str, **params) -> dict:
    request = {"mode": "topic", "topic": name, "lang": "en"}
    request.update(params)
    return engine.call(request)


def plain(value: dict | None) -> str:
    return "" if value is None else value["plain"]


def rhs(entry: str) -> sp.Expr:
    return sp.sympify(entry.split(" = ", 1)[1].replace("^", "**"))


def point(entry: str) -> sp.Tuple:
    return sp.sympify(entry.split(" = ", 1)[1])


def same_point(got: sp.Tuple, expected: sp.Tuple) -> bool:
    return len(got) == len(expected) and all(
        sp.simplify(a - b) == 0 for a, b in zip(got, expected)
    )


def assert_checks(native: dict) -> None:
    assert native["ok"], native.get("error_code")
    assert native["verified"]
    assert native["checks"], "a solved topic must report checks"
    for check in native["checks"]:
        assert check["ok"], (check["name_key"], check.get("detail_math"))


def test_line_2d_matches_sympy(engine: Engine) -> None:
    a1, b1, c1 = 2, 3, -7
    a2, b2, c2 = 1, -1, -1
    x0, y0 = 0, 0
    native = topic(
        engine,
        "geom_line_2d",
        a1=a1,
        b1=b1,
        c1=c1,
        a2=a2,
        b2=b2,
        c2=c2,
        x0=x0,
        y0=y0,
    )
    assert_checks(native)

    x, y = sp.symbols("x y", real=True)
    intersection = sp.solve(
        [a1 * x + b1 * y + c1, a2 * x + b2 * y + c2], [x, y], dict=True
    )[0]
    px, py = intersection[x], intersection[y]
    assert same_point(
        point("P = " + plain(native["solution"])), sp.Tuple(px, py)
    )

    functions = {entry.split(" = ", 1)[0]: entry for entry in native["functions"]}
    assert set(functions) == {"P", "d", "F", "R", "theta"}

    n1sq = a1 * a1 + b1 * b1
    signed = a1 * x0 + b1 * y0 + c1
    fx = sp.Rational(x0) - sp.Rational(signed * a1, n1sq)
    fy = sp.Rational(y0) - sp.Rational(signed * b1, n1sq)
    rx, ry = 2 * fx - x0, 2 * fy - y0
    assert same_point(point(functions["F"]), sp.Tuple(fx, fy))
    assert same_point(point(functions["R"]), sp.Tuple(rx, ry))
    assert sp.simplify(rhs(functions["d"]) - sp.Abs(signed) / sp.sqrt(n1sq)) == 0

    dot = a1 * a2 + b1 * b2
    cos_theta = sp.Abs(dot) / (sp.sqrt(a1 * a1 + b1 * b1) * sp.sqrt(a2 * a2 + b2 * b2))
    theta = sp.acos(cos_theta) * 180 / sp.pi
    # The engine prints four decimals with a trailing " deg".
    printed = functions["theta"].split(" = ", 1)[1]
    assert printed.endswith(" deg")
    assert abs(float(printed[:-4]) - float(theta.evalf())) < 5e-4


def test_line_2d_exact_coordinates(engine: Engine) -> None:
    native = topic(
        engine,
        "geom_line_2d",
        a1="sqrt(2)",
        b1="1",
        c1="0",
        a2="1",
        b2="-1",
        c2="-3",
        x0="pi",
        y0="0",
    )
    assert_checks(native)
    # The intersection stays exact: x = 3/(1+sqrt(2)) and y = x - 3.
    x = sp.Rational(3) / (1 + sp.sqrt(2))
    assert same_point(
        point("P = " + plain(native["solution"])), sp.Tuple(x, x - 3)
    )


def test_line_2d_parallel_and_coincident(engine: Engine) -> None:
    base = dict(a1="1", b1="-1", c1="0", x0="3", y0="0")
    parallel = topic(
        engine, "geom_line_2d", **base, a2="1", b2="-1", c2="1"
    )
    assert not parallel["ok"] and not parallel["verified"]
    assert parallel["error_code"] == "geom_parallel_lines"

    coincident = topic(
        engine, "geom_line_2d", **base, a2="2", b2="-2", c2="0"
    )
    assert not coincident["ok"]
    assert coincident["error_code"] == "geom_coincident_lines"

    degenerate = topic(
        engine,
        "geom_line_2d",
        a1="0",
        b1="0",
        c1="0",
        a2="1",
        b2="1",
        c2="-2",
        x0="0",
        y0="0",
    )
    assert not degenerate["ok"]
    assert degenerate["error_code"] == "geom_degenerate_line"


def test_scene_2d_primitives(engine: Engine) -> None:
    scene = engine.call(
        {
            "mode": "geom_scene_2d",
            "a1": "1",
            "b1": "-1",
            "c1": "0",
            "a2": "1",
            "b2": "1",
            "c2": "-2",
            "x0": "3",
            "y0": "0",
        }
    )
    assert scene["ok"], scene.get("error")
    prims = {prim["role"]: prim for prim in scene["prims"]}
    assert set(prims) == {"l1", "l2", "p", "q", "f", "r", "qf", "qr"}

    assert prims["l1"]["kind"] == "line"
    assert (prims["l1"]["a"], prims["l1"]["b"], prims["l1"]["c"]) == (1, -1, 0)
    assert (prims["l2"]["a"], prims["l2"]["b"], prims["l2"]["c"]) == (1, 1, -2)

    for role, expected in {
        "p": (1, 1),
        "q": (3, 0),
        "f": (1.5, 1.5),
        "r": (0, 3),
    }.items():
        assert prims[role]["kind"] == "point"
        assert (prims[role]["x"], prims[role]["y"]) == expected

    assert prims["qf"]["kind"] == "segment" and prims["qf"]["dashed"]
    assert prims["qr"]["kind"] == "segment" and prims["qr"]["dashed"]
    assert scene["xmin"] < 0 < 3 < scene["xmax"]
    assert scene["ymin"] < 0 < 3 < scene["ymax"]


def test_scene_2d_refuses_bad_coordinate(engine: Engine) -> None:
    scene = engine.call(
        {
            "mode": "geom_scene_2d",
            "a1": "sqrt(",
            "b1": "-1",
            "c1": "0",
        }
    )
    assert not scene["ok"]
    assert scene["error"]

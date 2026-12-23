"""Oracle tests for the foundational geometry workbenches.

The native engine is called through the same C ABI the app uses.  The two-line
workbench is checked against SymPy, and the 2D scene is checked for the exact
primitives the Flutter painter consumes.
"""

from __future__ import annotations

import ctypes
import json
import pathlib
import re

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


def functions(native: dict) -> dict[str, str]:
    return {entry.split(" = ", 1)[0]: entry for entry in native["functions"]}


def approximate(native: dict, prefix: str) -> float:
    entry = next(e for e in native["functions"] if e.startswith(prefix))
    return float(entry.split("~", 1)[1].split()[0])


def degrees(entry: str) -> float:
    return float(entry.split(" = ", 1)[1][: -len(" deg")])


def _polygon_text(points: list[tuple[sp.Expr, sp.Expr]]) -> str:
    return "; ".join(f"{x},{y}" for x, y in points)


def _polygon_ccw(
    points: list[tuple[sp.Expr, sp.Expr]],
) -> list[tuple[sp.Expr, sp.Expr]]:
    n = len(points)
    twice = sum(
        points[i][0] * points[(i + 1) % n][1]
        - points[i][1] * points[(i + 1) % n][0]
        for i in range(n)
    )
    return list(reversed(points)) if twice < 0 else list(points)


def _polygon_area(points: list[tuple[sp.Expr, sp.Expr]]) -> sp.Expr:
    if len(points) < 3:
        return sp.Integer(0)
    n = len(points)
    twice = sum(
        points[i][0] * points[(i + 1) % n][1]
        - points[i][1] * points[(i + 1) % n][0]
        for i in range(n)
    )
    return sp.Abs(twice) / 2


def _polygon_perimeter(points: list[tuple[sp.Expr, sp.Expr]]) -> sp.Expr:
    n = len(points)
    return sum(
        sp.sqrt(
            (points[(i + 1) % n][0] - points[i][0]) ** 2
            + (points[(i + 1) % n][1] - points[i][1]) ** 2
        )
        for i in range(n)
    )


def _clip_polygon(
    subject: list[tuple[sp.Expr, sp.Expr]],
    window: list[tuple[sp.Expr, sp.Expr]],
) -> list[tuple[sp.Expr, sp.Expr]]:
    """Sutherland-Hodgman in exact rational arithmetic, independent of C++."""

    def orient(a, b, c):
        return (b[0] - a[0]) * (c[1] - a[1]) - (
            b[1] - a[1]
        ) * (c[0] - a[0])

    def inside(a, b, p):
        return orient(a, b, p) >= 0

    def intersect(s, e, a, b):
        d = (b[0] - a[0], b[1] - a[1])
        es = (e[0] - s[0], e[1] - s[1])
        denom = es[0] * d[1] - es[1] * d[0]
        if denom == 0:
            return e
        t = ((a[0] - s[0]) * d[1] - (a[1] - s[1]) * d[0]) / denom
        return (s[0] + t * es[0], s[1] + t * es[1])

    output = _polygon_ccw(subject)
    for i in range(len(window)):
        a = window[i]
        b = window[(i + 1) % len(window)]
        if not output:
            break
        source = output
        output = []
        s = source[-1]
        for e in source:
            if inside(a, b, e):
                if not inside(a, b, s):
                    output.append(intersect(s, e, a, b))
                output.append(e)
            elif inside(a, b, s):
                output.append(intersect(s, e, a, b))
            s = e
        cleaned = []
        for p in output:
            if not cleaned or p != cleaned[-1]:
                cleaned.append(p)
        if len(cleaned) > 1 and cleaned[0] == cleaned[-1]:
            cleaned.pop()
        output = cleaned
    return output


def plane_coefficients(entry: str) -> tuple[sp.Expr, sp.Expr, sp.Expr, sp.Expr]:
    body = entry.split(" = ", 1)[1].removesuffix(" = 0")
    match = re.fullmatch(
        r"\s*([^ ]+) x \+ ([^ ]+) y \+ ([^ ]+) z \+ ([^ ]+)\s*", body
    )
    assert match, entry
    return tuple(sp.sympify(part) for part in match.groups())


def test_triangle_solver_matches_sympy(engine: Engine) -> None:
    native = topic(engine, "geom_triangle_solver", givens="sss", a=3, b=4, c=5)
    assert_checks(native)
    f = functions(native)

    sides = {"a": 3, "b": 4, "c": 5}
    s = sp.Rational(sum(sides.values()), 2)
    area = sp.sqrt(s * (s - 3) * (s - 4) * (s - 5))
    assert sp.simplify(rhs(f["area"]) - area) == 0
    assert sp.simplify(rhs(f["perimeter"]) - 12) == 0
    assert sp.simplify(rhs(f["s"]) - s) == 0
    assert sp.simplify(rhs(f["r"]) - area / s) == 0
    assert sp.simplify(rhs(f["R"]) - sp.Rational(3 * 4 * 5, 4) / area) == 0
    for side, other in (("a", "h_a"), ("b", "h_b"), ("c", "h_c")):
        assert sp.simplify(rhs(f[other]) - 2 * area / sides[side]) == 0

    def angle(opposite: int, left: int, right: int) -> float:
        cos = sp.Rational(left * left + right * right - opposite * opposite,
                          2 * left * right)
        return float(sp.acos(cos) * 180 / sp.pi)

    assert abs(degrees(f["A"]) - angle(3, 4, 5)) < 5e-3
    assert abs(degrees(f["B"]) - angle(4, 3, 5)) < 5e-3
    assert abs(degrees(f["C"]) - 90) < 5e-3


def test_triangle_solver_sas_and_failures(engine: Engine) -> None:
    native = topic(engine, "geom_triangle_solver", givens="sas", b=4, c=5,
                   alpha=60)
    assert_checks(native)
    f = functions(native)
    a = sp.sqrt(16 + 25 - 2 * 4 * 5 * sp.cos(sp.pi / 3))
    assert sp.simplify(rhs(f["a"]) - a) == 0
    assert sp.simplify(rhs(f["area"]) - sp.Rational(1, 2) * 4 * 5 *
                       sp.sin(sp.pi / 3)) == 0

    ambiguous = topic(engine, "geom_triangle_solver", givens="ssa", a=3, b=4,
                      alpha=30)
    assert_checks(ambiguous)
    assert "two triangles" in ambiguous["solution"]["plain"]
    second = next(e for e in ambiguous["functions"]
                  if e.startswith("solution 2: B ="))
    assert float(re.search(r"B = ([^ ]+) deg", second).group(1)) > 90
    sin_b = sp.Rational(4 * sp.sin(sp.pi / 6), 3)
    beta = sp.pi - sp.asin(sin_b)
    gamma = sp.pi - sp.pi / 6 - beta
    c2 = 3 * sp.sin(gamma) / sp.sin(sp.pi / 6)
    c2_text = second.split("c = ", 1)[1].split(",", 1)[0]
    assert abs(float(sp.sympify(c2_text)) - float(c2)) < 1e-6

    impossible = topic(engine, "geom_triangle_solver", givens="ssa", a=3, b=4,
                       alpha=90)
    assert not impossible["ok"]
    assert impossible["error_code"] == "geom_no_solution_ssa"

    broken = topic(engine, "geom_triangle_solver", givens="sss", a=1, b=1, c=3)
    assert not broken["ok"]
    assert broken["error_code"] == "geom_invalid_triangle"


def test_triangle_centers_match_sympy(engine: Engine) -> None:
    ax, ay, bx, by, cx, cy = 0, 0, 4, 0, 0, 3
    native = topic(engine, "geom_triangle_centers", x1=ax, y1=ay, x2=bx, y2=by,
                   x3=cx, y3=cy)
    assert_checks(native)
    f = functions(native)

    a, b, c = sp.sqrt(25), sp.sqrt(9), sp.sqrt(16)
    g = sp.Tuple(sp.Rational(ax + bx + cx, 3), sp.Rational(ay + by + cy, 3))
    assert same_point(point(f["G"]), g)

    # Circumcentre of the right triangle is the midpoint of the hypotenuse.
    o = sp.Tuple(sp.Rational(bx, 2), sp.Rational(cy, 2))
    assert same_point(point(f["O"]), o)

    i = sp.Tuple(
        sp.simplify((a * ax + b * bx + c * cx) / (a + b + c)),
        sp.simplify((a * ay + b * by + c * cy) / (a + b + c)),
    )
    assert same_point(point(f["I"]), i)

    h = sp.Tuple(ax + bx + cx - 2 * o[0], ay + by + cy - 2 * o[1])
    assert same_point(point(f["H"]), h)
    n = sp.Tuple((o[0] + h[0]) / 2, (o[1] + h[1]) / 2)
    assert same_point(point(f["N"]), n)
    assert sp.simplify(rhs(f["R9"]) - rhs(f["R"]) / 2) == 0

    collinear = topic(engine, "geom_triangle_centers", x1=0, y1=0, x2=1, y2=1,
                      x3=2, y3=2)
    assert not collinear["ok"]
    assert collinear["error_code"] == "geom_collinear_points"


def test_circle_theorems_match_sympy(engine: Engine) -> None:
    native = topic(
        engine,
        "geom_circle_theorems",
        h1=0, k1=0, r1=5, h2=4, k2=0, r2=3, h3=0, k3=4, r3=3,
        x0=6, y0=8,
    )
    assert_checks(native)
    f = functions(native)

    assert sp.simplify(rhs(f["power"]) - (6 * 6 + 8 * 8 - 25)) == 0
    assert sp.simplify(rhs(f["tangent"]) - sp.sqrt(75)) == 0

    x, y = sp.symbols("x y")
    polar = f["polar"].split(" = ", 1)[1].removesuffix(" = 0")
    assert sp.simplify(sp.sympify(polar.replace(" x", "*x").replace(" y", "*y"))
                       - (6 * x + 8 * y - 25)) == 0

    assert same_point(point(f["radical_center"]), sp.Tuple(4, 4))
    assert same_point(point(f["I1"]), sp.Tuple(4, 3))
    assert same_point(point(f["I2"]), sp.Tuple(4, -3))

    concentric = topic(
        engine,
        "geom_circle_theorems",
        h1=0, k1=0, r1=5, h2=0, k2=0, r2=3, h3=0, k3=0, r3=1,
        x0=6, y0=8,
    )
    assert not concentric["ok"]
    assert concentric["error_code"] == "geom_concentric_circles"


def test_polygon_metrics_match_sympy(engine: Engine) -> None:
    pts = [(0, 0), (4, 0), (4, 3), (2, 1), (0, 3)]
    native = topic(
        engine,
        "geom_polygon_metrics",
        n=5,
        px=1,
        py="3/2",
        **{f"x{i + 1}": p[0] for i, p in enumerate(pts)},
        **{f"y{i + 1}": p[1] for i, p in enumerate(pts)},
    )
    assert_checks(native)
    f = functions(native)

    twice = sum(
        pts[i][0] * pts[(i + 1) % 5][1] - pts[(i + 1) % 5][0] * pts[i][1]
        for i in range(5)
    )
    area = sp.Rational(twice, 2)
    assert sp.simplify(rhs(f["area"]) - area) == 0
    assert sp.simplify(rhs(f["signed_area"]) - area) == 0
    centroid_x = sp.Rational(
        sum((pts[i][0] + pts[(i + 1) % 5][0]) *
            (pts[i][0] * pts[(i + 1) % 5][1] -
             pts[(i + 1) % 5][0] * pts[i][1]) for i in range(5)),
        3 * twice,
    )
    centroid_y = sp.Rational(
        sum((pts[i][1] + pts[(i + 1) % 5][1]) *
            (pts[i][0] * pts[(i + 1) % 5][1] -
             pts[(i + 1) % 5][0] * pts[i][1]) for i in range(5)),
        3 * twice,
    )
    assert same_point(point(f["centroid"]), sp.Tuple(centroid_x, centroid_y))
    assert f["convex"].endswith("no")
    assert f["location"].endswith("inside")
    assert f["winding"].endswith("1")
    assert sp.simplify(rhs(f["hull_area"]) - 12) == 0
    assert sp.simplify(rhs(f["hull_perimeter"]) - 14) == 0

    too_few = topic(engine, "geom_polygon_metrics", n=2)
    assert not too_few["ok"]
    assert too_few["error_code"] == "geom_polygon_too_few_sides"


def test_similarity_ratios_match_sympy(engine: Engine) -> None:
    ax, ay, bx, by, cx, cy = 0, 0, 6, 0, 0, 8
    m, n = 2, 1
    native = topic(engine, "geom_similarity_ratios", x1=ax, y1=ay, x2=bx,
                   y2=by, x3=cx, y3=cy, m=m, n=n)
    assert_checks(native)
    f = functions(native)

    assert same_point(
        point(f["P"]),
        sp.Tuple(sp.Rational(n * ax + m * bx, m + n),
                 sp.Rational(n * ay + m * by, m + n)),
    )
    assert same_point(
        point(f["Q"]),
        sp.Tuple(sp.Rational(m * bx - n * ax, m - n),
                 sp.Rational(m * by - n * ay, m - n)),
    )
    assert same_point(point(f["M"]), sp.Tuple((ax + bx) / 2, (ay + by) / 2))

    ab = sp.sqrt((bx - ax) ** 2 + (by - ay) ** 2)
    ac = sp.sqrt((cx - ax) ** 2 + (cy - ay) ** 2)
    d = sp.Tuple((ac * bx + ab * cx) / (ab + ac),
                 (ac * by + ab * cy) / (ab + ac))
    assert same_point(point(f["D"]), d)
    assert sp.simplify(rhs(f["BD/DC"]) - ab / ac) == 0
    assert same_point(
        point(f["G"]),
        sp.Tuple(sp.Rational(ax + bx + cx, 3), sp.Rational(ay + by + cy, 3)),
    )
    assert sp.simplify(rhs(f["k"]) + sp.Rational(1, 2)) == 0

    zero = topic(engine, "geom_similarity_ratios", m=0, n=1)
    assert not zero["ok"]
    assert zero["error_code"] == "geom_nonpositive_length"


def test_solids_3d_formulas(engine: Engine) -> None:
    prism = topic(engine, "geom_solids_3d", solid="prism", a=3, b=4, h=5)
    assert_checks(prism)
    f = functions(prism)
    assert sp.simplify(rhs(f["surface_area"]) - 94) == 0
    assert sp.simplify(rhs(f["lateral_area"]) - 70) == 0
    assert sp.simplify(rhs(f["base_area"]) - 12) == 0
    assert sp.simplify(rhs(f["volume"]) - 60) == 0
    assert sp.simplify(rhs(f["diagonal"]) - sp.sqrt(50)) == 0

    sphere = topic(engine, "geom_solids_3d", solid="sphere", r=2)
    assert_checks(sphere)
    f = functions(sphere)
    assert sp.simplify(rhs(f["surface_area"]) - 16 * sp.pi) == 0
    assert sp.simplify(rhs(f["volume"]) - sp.Rational(32, 3) * sp.pi) == 0

    torus = topic(engine, "geom_solids_3d", solid="torus", R=5, r=2)
    assert_checks(torus)
    f = functions(torus)
    assert sp.simplify(rhs(f["surface_area"]) - 4 * sp.pi**2 * 5 * 2) == 0
    assert sp.simplify(rhs(f["volume"]) - 2 * sp.pi**2 * 5 * 4) == 0

    cube = topic(engine, "geom_solids_3d", solid="cube", a=2)
    assert_checks(cube)
    f = functions(cube)
    assert (rhs(f["vertices"]), rhs(f["edges"]), rhs(f["faces"])) == (8, 12, 6)

    unknown = topic(engine, "geom_solids_3d", solid="nope")
    assert not unknown["ok"]
    assert unknown["error_code"] == "geom_unknown_solid"


def test_vectors_3d_match_sympy(engine: Engine) -> None:
    u = sp.Matrix([1, 2, 3])
    v = sp.Matrix([4, 5, 6])
    w = sp.Matrix([1, 0, 2])
    native = topic(engine, "geom_vectors_3d",
                   **{f"u{i + 1}": int(u[i]) for i in range(3)},
                   **{f"v{i + 1}": int(v[i]) for i in range(3)},
                   **{f"w{i + 1}": int(w[i]) for i in range(3)})
    assert_checks(native)
    f = functions(native)

    assert sp.simplify(rhs(f["dot"]) - (u.T * v)[0]) == 0
    cross = u.cross(v)
    assert same_point(point(f["cross"]),
                      sp.Tuple(*[cross[i] for i in range(3)]))
    assert sp.simplify(rhs(f["|u x v|"]) - cross.norm()) == 0
    triple = u.dot(v.cross(w))
    assert sp.simplify(rhs(f["scalar_triple"]) - triple) == 0
    vector_triple = u.cross(v.cross(w))
    assert same_point(point(f["vector_triple"]),
                      sp.Tuple(*[vector_triple[i] for i in range(3)]))
    projection = (u.dot(v) / v.dot(v)) * v
    rejection = u - projection
    assert same_point(point(f["projection"]),
                      sp.Tuple(*[sp.simplify(projection[i]) for i in range(3)]))
    assert same_point(point(f["rejection"]),
                      sp.Tuple(*[sp.simplify(rejection[i]) for i in range(3)]))
    assert abs(degrees(f["angle"]) -
               float(sp.acos(u.dot(v) / (u.norm() * v.norm())) * 180 / sp.pi)) < 5e-3

    zero = topic(engine, "geom_vectors_3d", u1=0, u2=0, u3=0)
    assert not zero["ok"]
    assert zero["error_code"] == "geom_zero_vector"


def test_line_plane_3d_cases(engine: Engine) -> None:
    plane = topic(engine, "geom_line_plane_3d", case="plane3points")
    assert_checks(plane)
    f = functions(plane)
    a, b, c, d = plane_coefficients(f["plane"])
    assert (a, b, c) == (0, 0, 1) and d == 0
    assert same_point(point(f["normal"]), sp.Tuple(0, 0, 1))

    through = topic(engine, "geom_line_plane_3d", case="plane_normal",
                    x0=1, y0=2, z0=3, nx=0, ny=0, nz=1)
    assert_checks(through)
    a, b, c, d = plane_coefficients(functions(through)["plane"])
    assert sp.simplify(a * 1 + b * 2 + c * 3 + d) == 0

    meeting = topic(engine, "geom_line_plane_3d", case="line_plane")
    assert_checks(meeting)
    assert same_point(point(functions(meeting)["intersection"]),
                      sp.Tuple(0, 0, 0))

    pair = topic(engine, "geom_line_plane_3d", case="plane_plane")
    assert_checks(pair)
    f = functions(pair)
    assert abs(degrees(f["dihedral"]) - 90) < 5e-3
    assert same_point(point(f["direction"]), sp.Tuple(-1, 0, 0))

    skew = topic(engine, "geom_line_plane_3d", case="skew")
    assert_checks(skew)
    f = functions(skew)
    assert sp.simplify(rhs(f["distance"]) - 1) == 0

    unknown = topic(engine, "geom_line_plane_3d", case="nope")
    assert not unknown["ok"]
    assert unknown["error_code"] == "geom_unknown_case"


def test_sphere_3d_cases(engine: Engine) -> None:
    equation = topic(engine, "geom_sphere_3d", case="from_equation",
                     D=-2, E=-4, F=-6, G=10)
    assert_checks(equation)
    f = functions(equation)
    assert same_point(point(f["center"]), sp.Tuple(1, 2, 3))
    assert sp.simplify(rhs(f["radius"]) - 2) == 0

    through = topic(engine, "geom_sphere_3d", case="through4")
    assert_checks(through)
    f = functions(through)
    assert same_point(point(f["center"]), sp.Tuple(1, 1, 1))
    assert sp.simplify(rhs(f["radius"]) - sp.sqrt(3)) == 0

    tangent = topic(engine, "geom_sphere_3d", case="tangent_plane")
    assert_checks(tangent)
    a, b, c, d = plane_coefficients(functions(tangent)["plane"])
    # The plane touches the sphere at (3,4,0): 3x + 4y = 25.
    assert sp.simplify(a * 3 + b * 4 + c * 0 + d) == 0
    assert sp.simplify(a * 3 + b * 4 - 25) == 0

    cut = topic(engine, "geom_sphere_3d", case="plane_circle")
    assert_checks(cut)
    f = functions(cut)
    assert same_point(point(f["circle_center"]), sp.Tuple(0, 0, 0))
    assert sp.simplify(rhs(f["circle_radius"]) - 5) == 0

    two = topic(engine, "geom_sphere_3d", case="sphere_circle")
    assert_checks(two)
    f = functions(two)
    assert same_point(point(f["circle_center"]), sp.Tuple(4, 0, 0))
    assert sp.simplify(rhs(f["circle_radius"]) - 3) == 0

    imaginary = topic(engine, "geom_sphere_3d", case="from_equation",
                      D=0, E=0, F=0, G=1)
    assert not imaginary["ok"]
    assert imaginary["error_code"] == "geom_degenerate_sphere"


def test_coords_convert_matches_sympy(engine: Engine) -> None:
    polar = topic(engine, "geom_coords_convert", system="polar", r=2, theta=60)
    assert_checks(polar)
    f = functions(polar)
    assert sp.simplify(rhs(f["x"]) - 1) == 0
    assert sp.simplify(rhs(f["y"]) - sp.sqrt(3)) == 0
    assert rhs(f["jacobian"]) == sp.Symbol("r")

    cylindrical = topic(engine, "geom_coords_convert", system="cylindrical",
                        r=2, theta=60, z=3)
    assert_checks(cylindrical)
    f = functions(cylindrical)
    assert sp.simplify(rhs(f["x"]) - 1) == 0
    assert sp.simplify(rhs(f["y"]) - sp.sqrt(3)) == 0
    assert sp.simplify(rhs(f["z"]) - 3) == 0

    spherical = topic(engine, "geom_coords_convert", system="spherical",
                      rho=2, theta=60, phi=60)
    assert_checks(spherical)
    f = functions(spherical)
    assert sp.simplify(rhs(f["x"]) - sp.sqrt(3) / 2) == 0
    assert sp.simplify(rhs(f["y"]) - sp.Rational(3, 2)) == 0
    assert sp.simplify(rhs(f["z"]) - 1) == 0
    assert f["jacobian"].endswith("rho^2 sin(phi)")

    unknown = topic(engine, "geom_coords_convert", system="nope")
    assert not unknown["ok"]
    assert unknown["error_code"] == "geom_unknown_coordinate_system"


def test_scene_2d_centre_circle_polygon_similarity(engine: Engine) -> None:
    centre = engine.call(
        {"mode": "geom_scene_2d", "x1": 0, "y1": 0, "x2": 4, "y2": 0,
         "x3": 0, "y3": 3}
    )
    assert centre["ok"], centre.get("error")
    roles = {prim["role"] for prim in centre["prims"]}
    assert {"tri", "circum", "euler", "v1", "v2", "v3", "g", "o", "i",
            "h", "n"} <= roles
    assert centre["xmin"] < 0 < 4 < centre["xmax"]

    circle = engine.call(
        {"mode": "geom_scene_2d", "h1": 0, "k1": 0, "r1": 5,
         "h2": 4, "k2": 0, "r2": 3, "h3": 0, "k3": 4, "r3": 3,
         "x0": 6, "y0": 8}
    )
    assert circle["ok"], circle.get("error")
    roles = {prim["role"] for prim in circle["prims"]}
    assert {"c1", "c2", "c3", "o1", "o2", "o3", "q", "radical",
            "i1", "i2"} <= roles
    drawn = {prim["role"]: prim for prim in circle["prims"]
             if prim["kind"] == "circle"}
    assert set(drawn) == {"c1", "c2", "c3"}
    assert drawn["c1"]["r"] == 5
    assert (drawn["c2"]["x"], drawn["c2"]["y"], drawn["c2"]["r"]) == (4, 0, 3)
    assert drawn["c3"]["r"] == 3

    polygon = engine.call(
        {"mode": "geom_scene_2d", "n": 4,
         "x1": 0, "y1": 0, "x2": 0, "y2": 2, "x3": 2, "y3": 2,
         "x4": 2, "y4": 0, "px": 5, "py": 5}
    )
    assert polygon["ok"], polygon.get("error")
    roles = {prim["role"] for prim in polygon["prims"]}
    assert {"poly", "v1", "v2", "v3", "v4", "q", "hull", "centroid"} <= roles

    similarity = engine.call(
        {"mode": "geom_scene_2d", "x1": 0, "y1": 0, "x2": 6, "y2": 0,
         "x3": 0, "y3": 8, "m": 2, "n": 1}
    )
    assert similarity["ok"], similarity.get("error")
    roles = {prim["role"] for prim in similarity["prims"]}
    assert {"tri", "p", "external", "mid", "bisector", "angle_bisector",
            "g", "medial", "v1", "v2", "v3"} <= roles

    collinear = engine.call(
        {"mode": "geom_scene_2d", "x1": 0, "y1": 0, "x2": 1, "y2": 1,
         "x3": 2, "y3": 2}
    )
    assert not collinear["ok"]
    assert collinear["error"]


# --------------------------------------------------------------------------
# Phase 2: curves, Frenet frames, arc length, isoclines and phase geometry.
# --------------------------------------------------------------------------


def _curvature(x: sp.Expr, y: sp.Expr, t: sp.Symbol) -> sp.Expr:
    dx, dy = sp.diff(x, t), sp.diff(y, t)
    ddx, ddy = sp.diff(dx, t), sp.diff(dy, t)
    return sp.simplify((dx * ddy - dy * ddx) / (dx * dx + dy * dy) ** sp.Rational(3, 2))


def test_curve_2d_diff_matches_sympy(engine: Engine) -> None:
    t = sp.Symbol("t")

    circle = topic(engine, "geom_curve_2d_diff")
    assert_checks(circle)
    assert plain(circle["solution"]) == "kappa = 1"
    f = functions(circle)
    assert sp.simplify(rhs(f["kappa(t)"]) - _curvature(sp.cos(t), sp.sin(t), t)) == 0
    assert rhs(f["speed"]) == 1

    parabola = topic(
        engine, "geom_curve_2d_diff", form="explicit", y="x^2", var="x", at=1
    )
    assert_checks(parabola)
    s = sp.Symbol("x")
    expected = _curvature(s, s**2, s).subs(s, 1)
    got = sp.sympify(plain(parabola["solution"]).split(" = ")[1].replace("^", "**"))
    assert sp.simplify(got - expected) == 0
    assert sp.simplify(rhs(functions(parabola)["kappa(x)"]) - _curvature(s, s**2, s)) == 0

    cardioid = topic(
        engine, "geom_curve_2d_diff", form="polar", r="1+cos(t)", at="pi/2"
    )
    assert_checks(cardioid)
    radius = 1 + sp.cos(t)
    expected = _curvature(radius * sp.cos(t), radius * sp.sin(t), t).subs(
        t, sp.pi / 2
    )
    got = sp.sympify(
        plain(cardioid["solution"]).split(" = ")[1].replace("^", "**")
    )
    assert sp.simplify(got - expected) == 0

    unknown = topic(engine, "geom_curve_2d_diff", form="nope")
    assert not unknown["ok"]
    assert unknown["error_code"] == "geom_unknown_curve_form"

    singular = topic(
        engine, "geom_curve_2d_diff", form="parametric", x="t^2", y="t^3", at=0
    )
    assert not singular["ok"]
    assert singular["error_code"] == "geom_non_regular_curve"


def test_frenet_3d_matches_sympy(engine: Engine) -> None:
    tr = sp.Symbol("t", real=True)
    r = sp.Matrix([sp.cos(tr), sp.sin(tr), tr])
    r1, r2, r3 = (sp.diff(r, tr, n) for n in (1, 2, 3))
    cross = r1.cross(r2)
    kappa = sp.simplify(cross.norm() / r1.norm() ** 3)
    tau = sp.simplify(cross.dot(r3) / cross.dot(cross))

    helix = topic(engine, "geom_frenet_3d")
    assert_checks(helix)
    f = functions(helix)
    assert sp.simplify(rhs(f["kappa"]) - kappa) == 0
    assert sp.simplify(rhs(f["tau"]) - tau) == 0
    assert sp.simplify(rhs(f["kappa(t)"]) - kappa) == 0
    assert sp.simplify(rhs(f["tau(t)"]) - tau) == 0
    for key in ("T", "N", "B"):
        vector = sp.Matrix(sp.sympify(f[key].split(" = ")[1]))
        assert sp.simplify(vector.norm() - 1) == 0
    assert sp.simplify(
        sp.Matrix(sp.sympify(f["T"].split(" = ")[1])).dot(
            sp.Matrix(sp.sympify(f["N"].split(" = ")[1]))
        )
    ) == 0

    line = topic(engine, "geom_frenet_3d", x="t", y="2*t", z="3*t")
    assert line["ok"] and line["verified"]
    assert plain(line["solution"]) == "kappa = 0"
    assert "warning.geom_straight_line_frame_undefined" in line["warnings"]

    planar = topic(engine, "geom_frenet_3d", x="cos(t)", y="sin(t)", z="0")
    assert_checks(planar)
    assert rhs(functions(planar)["tau"]) == 0


def test_osculating_evolute_matches_sympy(engine: Engine) -> None:
    circle = topic(engine, "geom_osculating_evolute")
    assert_checks(circle)
    f = functions(circle)
    assert same_point(point(f["C"]), sp.Tuple(0, 0))
    assert same_point(point(f["E(t)"]), sp.Tuple(0, 0))
    assert rhs(f["rho"]) == 1
    assert sp.simplify(rhs(f["s(t)"]) - sp.Symbol("t")) == 0

    parabola = topic(
        engine, "geom_osculating_evolute", form="explicit", y="x^2", var="x", at=1
    )
    assert_checks(parabola)
    s = sp.Symbol("x")
    dx, dy = 1, 2 * s
    speed = sp.sqrt(dx * dx + dy * dy)
    kappa = 2 / (1 + 4 * s**2) ** sp.Rational(3, 2)
    center = sp.Tuple(s - dy / (speed * kappa), s**2 + dx / (speed * kappa))
    got = point(functions(parabola)["C"])
    assert same_point(got, sp.Tuple(*(value.subs(s, 1) for value in center)))
    assert sp.simplify(
        rhs(functions(parabola)["s(x)"])
        - (sp.asinh(2 * s) + 2 * s * sp.sqrt(1 + 4 * s**2)) / 4
    ) == 0

    flat = topic(
        engine, "geom_osculating_evolute", form="explicit", y="0", var="x", at=0
    )
    assert not flat["ok"]
    assert flat["error_code"] == "geom_zero_curvature"


def test_arc_reparam_matches_sympy(engine: Engine) -> None:
    t = sp.Symbol("t")

    circle = topic(
        engine, "geom_arc_reparam", x="cos(t)", y="sin(t)", z="0",
        t0=0, t1="2*pi",
    )
    assert_checks(circle)
    f = functions(circle)
    assert sp.simplify(rhs(f["s(t)"]) - t) == 0
    assert sp.simplify(rhs(f["t(s)"]) - sp.Symbol("s")) == 0

    helix = topic(
        engine, "geom_arc_reparam", x="cos(t)", y="sin(t)", z="t",
        t0=0, t1="2*pi",
    )
    assert_checks(helix)
    assert sp.simplify(rhs(functions(helix)["s(t)"]) - sp.sqrt(2) * t) == 0

    parabola = topic(
        engine, "geom_arc_reparam", x="t", y="t^2", z="0", t0=0, t1=1
    )
    assert_checks(parabola)
    expected = (sp.asinh(2 * t) + 2 * t * sp.sqrt(1 + 4 * t**2)) / 4
    assert sp.simplify(rhs(functions(parabola)["s(t)"]) - expected) == 0
    assert "warning.geom_arc_inversion_numeric" in parabola["warnings"]


def test_isoclines_match_sympy(engine: Engine) -> None:
    x, y = sp.symbols("x y")
    native = topic(engine, "geom_isoclines", f="x^2+y^2", m="0,1")
    assert_checks(native)
    assert plain(native["solution"]) == "dy/dx = x^2 + y^2"
    f = functions(native)
    assert set(f) == {"dy/dx", "isocline(0)", "isocline(1)"}
    for m in (0, 1):
        body = f[f"isocline({m})"].split(" = ", 1)[1].removesuffix(" = 0")
        assert sp.simplify(sp.sympify(body.replace("^", "**")) - (x**2 + y**2 - m)) == 0

    rational = topic(engine, "geom_isoclines", p="1", q="y-x", m="0")
    assert_checks(rational)
    assert sp.simplify(
        sp.sympify(functions(rational)["dy/dx"].split(" = ")[1].replace("^", "**"))
        - (y - x)
    ) == 0

    degenerate = topic(engine, "geom_isoclines", p="0", q="y")
    assert not degenerate["ok"]
    assert degenerate["error_code"] == "geom_degenerate_field"


def test_phase_geometry_matches_sympy(engine: Engine) -> None:
    centre = topic(engine, "geom_phase_geometry", a=0, b=1, c=-1, d=0)
    assert_checks(centre)
    assert plain(centre["solution"]) == "type = center"
    f = functions(centre)
    assert f["lambda"].endswith("+/- i 1")
    assert sp.sympify(f["tr"].split(" = ")[1]) == 0
    assert sp.sympify(f["det"].split(" = ")[1]) == 1

    saddle = topic(engine, "geom_phase_geometry", a=1, b=0, c=0, d=-1)
    assert_checks(saddle)
    matrix = sp.Matrix([[1, 0], [0, -1]])
    f = functions(saddle)
    got = {sp.sympify(f["lambda_1"].split(" = ")[1]),
           sp.sympify(f["lambda_2"].split(" = ")[1])}
    assert got == set(matrix.eigenvals())
    assert f["stable_subspace"] == "stable_subspace = span(v_2)"
    assert f["unstable_subspace"] == "unstable_subspace = span(v_1)"

    node = topic(engine, "geom_phase_geometry", a=-1, b=1, c=0, d=-2)
    assert_checks(node)
    assert plain(node["solution"]) == "type = stable_node"
    matrix = sp.Matrix([[-1, 1], [0, -2]])
    f = functions(node)
    for key, eigenvalue in (("v_1", -1), ("v_2", -2)):
        vector = sp.Matrix(sp.sympify(f[key].split(" = ")[1]))
        assert sp.simplify(matrix * vector - eigenvalue * vector) == sp.zeros(2, 1)

    nonlinear = topic(
        engine, "geom_phase_geometry",
        f="x - x*y", g="y - x*y", x0="1", y0="1",
    )
    assert_checks(nonlinear)
    assert plain(nonlinear["solution"]) == "type = saddle"
    f = functions(nonlinear)
    assert f["equilibrium"] == "equilibrium = (1, 1)"
    jacobian = sp.Matrix(sp.sympify(f["jacobian"].split(" = ")[1]))
    x, y = sp.symbols("x y")
    expected = sp.Matrix([[x - x * y, y - x * y]]).jacobian([x, y]).subs({x: 1, y: 1})
    assert sp.simplify(jacobian - expected) == sp.zeros(2, 2)

    off_equilibrium = topic(
        engine, "geom_phase_geometry",
        f="x - x*y", g="y - x*y", x0="0", y0="1",
    )
    assert not off_equilibrium["ok"]
    assert off_equilibrium["error_code"] == "geom_not_equilibrium"


def matrix_entry(entry: str) -> sp.Matrix:
    return sp.Matrix(sp.sympify(entry.split(" = ", 1)[1]))


def eigenvalues_with_multiplicity(matrix: sp.Matrix) -> list[sp.Expr]:
    values: list[sp.Expr] = []
    for value, multiplicity in matrix.eigenvals().items():
        values.extend([value] * multiplicity)
    return sorted(values)


def test_transform_2d_matches_sympy(engine: Engine) -> None:
    native = topic(
        engine, "geom_transform_2d",
        kind="rotate", angle=90, px=1, py=2,
    )
    assert_checks(native)
    f = functions(native)
    rotation = sp.Matrix([[0, -1], [1, 0]])
    assert matrix_entry(f["matrix"]) == rotation
    assert matrix_entry(f["inverse"]) * rotation == sp.eye(2)
    assert sp.sympify(f["det"].split(" = ")[1]) == 1
    p = sp.Matrix([1, 2])
    image = sp.Tuple(*list(rotation * p))
    assert sp.sympify(f["image_point"].split(" = ")[1]) == image

    singular = topic(
        engine, "geom_transform_2d",
        kind="matrix", a=1, b=2, c=2, d=4,
    )
    assert singular["ok"]
    assert functions(singular)["inverse"] == "inverse = none"
    assert sp.sympify(functions(singular)["det"].split(" = ")[1]) == 0


def test_transform_3d_matches_sympy(engine: Engine) -> None:
    native = topic(
        engine, "geom_transform_3d",
        kind="axis_angle", axis="z", angle=90, px=1, py=2, pz=3,
    )
    assert_checks(native)
    f = functions(native)
    rotation = matrix_entry(f["matrix"])
    assert sp.simplify(rotation.T * rotation - sp.eye(3)) == sp.zeros(3, 3)
    assert sp.simplify(rotation.det() - 1) == 0
    p = sp.Matrix([1, 2, 3])
    image = rotation * p
    assert sp.sympify(f["image_point"].split(" = ")[1]) == sp.Tuple(
        image[0], image[1], image[2]
    )
    # The quaternion has unit norm (printed with six decimals).
    quaternion = sp.sympify(f["quaternion"].split(" = ")[1])
    assert abs(float(sum(q * q for q in quaternion)) - 1.0) < 1e-5

    affine = topic(
        engine, "geom_transform_3d",
        kind="matrix", m="1 0 0 5; 0 1 0 6; 0 0 1 7",
        px=1, py=2, pz=3,
    )
    assert_checks(affine)
    g = functions(affine)
    assert g["image_origin"] == "image_origin = (5, 6, 7)"
    assert g["image_point"] == "image_point = (6, 8, 10)"

    # Parenthesised matrix entries must keep their exact form: the list
    # parser used to replace every parenthesis with a space and then split
    # sqrt(2) into the tokens "sqrt" and "2".
    irrational = topic(
        engine, "geom_transform_3d",
        kind="matrix", m="(sqrt(2) 0 0 0; 0 1 0 0; 0 0 1 0)",
    )
    assert_checks(irrational)
    assert "sqrt(2)" in functions(irrational)["matrix"]

    # The geometric SVD of a diagonal scale has singular values (4, 3, 2).
    scaled = topic(
        engine, "geom_transform_3d",
        kind="scale", sx=2, sy=3, sz=4,
    )
    assert_checks(scaled)
    f = functions(scaled)
    values = [
        float(sp.sympify(part))
        for part in f["singular_values"].split(" = ")[1].strip("()").split(", ")
    ]
    expected = sorted(
        float(value) for value in sp.diag(2, 3, 4).singular_values()
    )[::-1]
    assert all(abs(a - b) < 1e-5 for a, b in zip(values, expected))
    u = sp.Matrix(sp.sympify(f["svd_U"].split(" = ")[1]))
    v = sp.Matrix(sp.sympify(f["svd_V"].split(" = ")[1]))
    reconstructed = u * sp.diag(*[sp.Float(value) for value in values]) * v.T
    target = sp.diag(2, 3, 4)
    for i in range(3):
        for j in range(3):
            assert abs(float(reconstructed[i, j]) - float(target[i, j])) < 1e-5


def test_conic_classification_matches_sympy(engine: Engine) -> None:
    x, y = sp.symbols("x y", real=True)
    circle = topic(
        engine, "geom_conic_classify",
        a=1, b=0, c=1, d=-2, e=0, f=0,
    )
    assert_checks(circle)
    assert plain(circle["solution"]) == "type = circle"
    f = functions(circle)
    assert sp.sympify(f["discriminant"].split(" = ")[1]) == -4
    expr = x**2 + y**2 - 2 * x
    centre = sp.solve([sp.diff(expr, x), sp.diff(expr, y)], [x, y], dict=True)[0]
    assert point(f["center"]) == sp.Tuple(centre[x], centre[y])
    # Independent canonical form: eigenvalues of the quadratic part, with the
    # constant evaluated at the centre.
    quadratic = sp.Matrix([[1, 0], [0, 1]])
    eigenvalues = eigenvalues_with_multiplicity(quadratic)
    constant = expr.subs({x: centre[x], y: centre[y]})
    canonical = sp.sympify(
        f["canonical"].split(" = ")[1].replace("^", "**")
    )
    X, Y = sp.symbols("X Y")
    expected = eigenvalues[0] * X**2 + eigenvalues[1] * Y**2 + constant
    assert sp.simplify(canonical - expected) == 0

    hyperbola = topic(
        engine, "geom_conic_classify",
        a=1, b=0, c=-1, d=0, e=0, f=-1,
    )
    assert_checks(hyperbola)
    assert plain(hyperbola["solution"]) == "type = hyperbola"
    assert functions(hyperbola)["canonical"] == "canonical = X^2 - Y^2 - 1 = 0"

    parabola = topic(
        engine, "geom_conic_classify",
        a=0, b=0, c=1, d=-1, e=0, f=0,
    )
    assert_checks(parabola)
    assert plain(parabola["solution"]) == "type = parabola"

    double_line = topic(
        engine, "geom_conic_classify",
        a=1, b=0, c=0, d=-2, e=0, f=1,
    )
    assert_checks(double_line)
    assert plain(double_line["solution"]) == "type = one line"

    irrational = topic(
        engine, "geom_conic_classify", a="sqrt(2)", b=0, c=1,
    )
    assert not irrational["ok"]
    assert irrational["error_code"] == "geom_nonrational_coefficient"


def _quadric_signature(matrix: sp.Matrix) -> tuple[int, int, int]:
    values: list[sp.Expr] = []
    for value, multiplicity in matrix.eigenvals().items():
        values.extend([value] * multiplicity)
    positive = sum(1 for value in values if value.is_positive)
    negative = sum(1 for value in values if value.is_negative)
    return positive, negative, len(values) - positive - negative


def test_quadric_classification_matches_sympy(engine: Engine) -> None:
    sphere = topic(engine, "geom_quadric_classify")
    assert_checks(sphere)
    assert plain(sphere["solution"]) == "type = ellipsoid"
    f = functions(sphere)
    matrix = sp.eye(3)
    assert _quadric_signature(matrix) == (3, 0, 0)
    assert f["signature"] == "signature = (3, 0, 0)"
    b = sp.zeros(3, 1)
    c = sp.Integer(-1)
    reduced = (b.T * matrix.inv() * b)[0] / 4 - c
    assert sp.sympify(f["r"].split(" = ")[1]) == reduced
    eigenvalues = eigenvalues_with_multiplicity(matrix)
    for index, value in enumerate(eigenvalues, start=1):
        assert sp.sympify(f[f"lambda_{index}"].split(" = ")[1]) == value

    one_sheet = topic(
        engine, "geom_quadric_classify",
        a=1, b=1, c=-1, j=-1,
    )
    assert_checks(one_sheet)
    assert plain(one_sheet["solution"]) == "type = hyperboloid of one sheet"
    assert functions(one_sheet)["signature"] == "signature = (2, 1, 0)"

    cone = topic(
        engine, "geom_quadric_classify",
        a=1, b=1, c=-1, j=0,
    )
    assert_checks(cone)
    assert plain(cone["solution"]) == "type = elliptic cone"

    parabolic = topic(
        engine, "geom_quadric_classify",
        a=1, b=0, c=0, i=-1, j=0,
    )
    assert_checks(parabolic)
    assert plain(parabolic["solution"]) == "type = parabolic cylinder"
    assert functions(parabolic)["rank"] == "rank = 1"

    planes = topic(
        engine, "geom_quadric_classify",
        a=1, b=0, c=0, j=-1,
    )
    assert_checks(planes)
    assert plain(planes["solution"]) == "type = two planes"

    irrational = topic(
        engine, "geom_quadric_classify", a="sqrt(2)", b=1, c=1,
    )
    assert not irrational["ok"]
    assert irrational["error_code"] == "geom_nonrational_coefficient"


_QUADRIC_TABLE = [
    ("ellipsoid", {}, (3, 0, 0)),
    ("hyperboloid of one sheet",
     {"a": 1, "b": 1, "c": -1, "j": -1}, (2, 1, 0)),
    ("hyperboloid of two sheets",
     {"a": 1, "b": 1, "c": -1, "j": 1}, (2, 1, 0)),
    ("no solution", {"a": 1, "b": 1, "c": 1, "j": 1}, (3, 0, 0)),
    ("point", {"a": 1, "b": 1, "c": 1, "j": 0}, (3, 0, 0)),
    ("elliptic cone",
     {"a": 1, "b": 1, "c": -1, "j": 0}, (2, 1, 0)),
    ("elliptic paraboloid",
     {"a": 1, "b": 1, "c": 0, "i": -1, "j": 0}, (2, 0, 1)),
    ("hyperbolic paraboloid",
     {"a": 1, "b": -1, "c": 0, "i": -1, "j": 0}, (1, 1, 1)),
    ("hyperbolic cylinder",
     {"a": 1, "b": -1, "c": 0, "j": -1}, (1, 1, 1)),
    ("elliptic cylinder",
     {"a": 1, "b": 1, "c": 0, "j": -1}, (2, 0, 1)),
    ("two planes", {"a": 1, "b": 0, "c": 0, "j": -1}, (1, 0, 2)),
    ("line", {"a": 1, "b": 1, "c": 0, "j": 0}, (2, 0, 1)),
    ("parabolic cylinder",
     {"a": 1, "b": 0, "c": 0, "i": -1, "j": 0}, (1, 0, 2)),
    ("one plane", {"a": 1, "b": 0, "c": 0, "j": 0}, (1, 0, 2)),
    ("plane", {"a": 0, "b": 0, "c": 0, "i": -1, "j": 0}, (0, 0, 3)),
    ("all points",
     {"a": 0, "b": 0, "c": 0, "d": 0, "e": 0, "f": 0, "g": 0, "h": 0,
      "i": 0, "j": 0}, (0, 0, 3)),
]


@pytest.mark.parametrize("name,params,signature", _QUADRIC_TABLE)
def test_quadric_table_matches_sympy(
    engine: Engine,
    name: str,
    params: dict[str, int],
    signature: tuple[int, int, int],
) -> None:
    native = topic(engine, "geom_quadric_classify", **params)
    assert_checks(native)
    assert plain(native["solution"]) == f"type = {name}"
    f = functions(native)

    values = {key: sp.Rational(params.get(key, 1 if key in "abc" else 0))
              for key in ("a", "b", "c", "d", "e", "f", "g", "h", "i")}
    values["j"] = sp.Rational(params.get("j", -1))
    a, b, c, d, e, ff, g, h, i = (
        values[key] for key in ("a", "b", "c", "d", "e", "f", "g", "h", "i")
    )
    c0 = values["j"]
    matrix = sp.Matrix([
        [a, d / 2, e / 2],
        [d / 2, b, ff / 2],
        [e / 2, ff / 2, c],
    ])
    bvec = sp.Matrix([g, h, i])
    assert _quadric_signature(matrix) == signature
    assert f["signature"] == (
        f"signature = ({signature[0]}, {signature[1]}, {signature[2]})"
    )
    assert sp.sympify(f["det3"].split(" = ")[1]) == matrix.det()
    augmented = matrix.row_join(bvec / 2).col_join(
        (bvec / 2).T.row_join(sp.Matrix([[c0]]))
    )
    assert sp.sympify(f["det4"].split(" = ")[1]) == augmented.det()
    if signature[2] == 0:
        reduced = (bvec.T * matrix.inv() * bvec)[0] / 4 - c0
        assert sp.sympify(f["r"].split(" = ")[1]) == reduced


def test_quadratic_form_matches_sympy(engine: Engine) -> None:
    indefinite = topic(engine, "geom_quadratic_form", n=2, m="1 2; 2 1")
    assert_checks(indefinite)
    assert plain(indefinite["solution"]) == "definiteness = indefinite"
    matrix = sp.Matrix([[1, 2], [2, 1]])
    f = functions(indefinite)
    got = sorted(
        sp.sympify(f[f"lambda_{index}"].split(" = ")[1]) for index in (1, 2)
    )
    assert got == eigenvalues_with_multiplicity(matrix)

    definite = topic(
        engine, "geom_quadratic_form", n=3, m="1 0 0; 0 2 0; 0 0 3",
    )
    assert_checks(definite)
    assert plain(definite["solution"]) == "definiteness = positive definite"
    assert functions(definite)["diagonal"] == "diagonal = y_1^2 + 2 y_2^2 + 3 y_3^2"

    nonsymmetric = topic(engine, "geom_quadratic_form", n=2, m="1 2; 0 1")
    assert not nonsymmetric["ok"]
    assert nonsymmetric["error_code"] == "geom_not_symmetric"

    # A positive-definite form is an ellipsoid; its Cholesky factor maps it
    # to the unit ball and the semi-axes are 1/sqrt(lambda).
    ellipsoid = topic(
        engine, "geom_quadratic_form", n=2, m="2 1; 1 2",
    )
    assert_checks(ellipsoid)
    f = functions(ellipsoid)
    q = sp.Matrix([[2, 1], [1, 2]])
    lower = sp.Matrix(sp.sympify(f["cholesky"].split(" = ")[1]))
    assert sp.simplify(lower * lower.T - q) == sp.zeros(2, 2)
    axes = sorted(
        sp.sympify(f[f"semi_axis_{index}"].split(" = ")[1])
        for index in (1, 2)
    )
    expected = sorted(1 / sp.sqrt(value) for value in q.eigenvals())
    assert all(sp.simplify(a - b) == 0 for a, b in zip(axes, expected))

    # Irrational entries cannot take the exact rational path.  The signature
    # must still come from numeric eigenvalues instead of collapsing to
    # (0, 0, 0) with rank 0.
    irrational = topic(
        engine, "geom_quadratic_form", n=2, m="1 sqrt(2); sqrt(2) 1",
    )
    assert irrational["ok"] and irrational["verified"]
    assert not irrational["closed_form"]
    assert (
        "warning.geom_quadratic_form_numeric_eigenvalues"
        in irrational["warnings"]
    )
    fi = functions(irrational)
    assert fi["definiteness"] == "definiteness = indefinite"
    assert fi["signature"] == "signature = (1, 1, 0)"
    assert fi["rank"] == "rank = 2"
    values = sorted(approximate(irrational, f"lambda_{index}") for index in (1, 2))
    assert abs(values[0] - (1 - sp.sqrt(2))) < 1e-5
    assert abs(values[1] - (1 + sp.sqrt(2))) < 1e-5

    # A free symbol is not a number: the numeric evaluator would read it as
    # zero and certify a false inertia.
    symbolic = topic(engine, "geom_quadratic_form", n=2, m="a 0; 0 1")
    assert not symbolic["ok"]
    assert symbolic["error_code"] == "geom_bad_data"


def test_least_squares_matches_sympy(engine: Engine) -> None:
    xs = [0, 1, 2, 3]
    ys = [1, 3, 2, 5]
    native = topic(
        engine, "geom_least_squares_fit",
        xs="0, 1, 2, 3", ys="1, 3, 2, 5", degree=1,
    )
    assert_checks(native)
    f = functions(native)
    degree = 1
    size = degree + 1
    G = sp.Matrix(
        size,
        size,
        lambda i, j: sum(sp.Integer(x) ** (i + j) for x in xs),
    )
    h = sp.Matrix(
        size,
        1,
        lambda i, _: sum(sp.Integer(x) ** i * y for x, y in zip(xs, ys)),
    )
    coefficients = G.solve(h)
    for index in range(size):
        assert sp.sympify(f[f"c_{index}"].split(" = ")[1]) == coefficients[index]
    sse = sum(
        (sum(coefficients[i] * sp.Integer(x) ** i for i in range(size)) - y) ** 2
        for x, y in zip(xs, ys)
    )
    assert sp.sympify(f["sse"].split(" = ")[1]) == sse

    exact = topic(
        engine, "geom_least_squares_fit",
        xs="-1, 0, 1, 2", ys="2, 1, 2, 5", degree=2,
    )
    assert_checks(exact)
    assert functions(exact)["sse"] == "sse = 0"

    underdetermined = topic(
        engine, "geom_least_squares_fit",
        xs="0, 1, 2", ys="1, 2, 3", degree=3,
    )
    assert not underdetermined["ok"]
    assert underdetermined["error_code"] == "geom_underdetermined"


def test_least_squares_variants_match_sympy(engine: Engine) -> None:
    # Kasa circle: the four unit-circle points are fitted exactly.
    circle = topic(
        engine, "geom_least_squares_fit",
        kind="circle", xs="0, 1, 0, -1", ys="1, 0, -1, 0",
    )
    assert_checks(circle)
    f = functions(circle)
    center = sp.Matrix(list(sp.sympify(f["center"].split(" = ")[1])))
    assert center == sp.Matrix([0, 0])
    assert sp.sympify(f["radius"].split(" = ")[1]) == 1

    # Total least squares: the normal is the small eigenvector of the
    # centred covariance matrix.
    xs = [0, 1, 2, 3]
    ys = [1, 3, 2, 5]
    tls = topic(
        engine, "geom_least_squares_fit",
        kind="tls", xs="0, 1, 2, 3", ys="1, 3, 2, 5",
    )
    assert_checks(tls)
    f = functions(tls)
    xbar = sp.Rational(sum(xs), len(xs))
    ybar = sp.Rational(sum(ys), len(ys))
    sxx = sum((sp.Integer(x) - xbar) ** 2 for x in xs)
    syy = sum((sp.Integer(y) - ybar) ** 2 for y in ys)
    sxy = sum(
        (sp.Integer(x) - xbar) * (sp.Integer(y) - ybar)
        for x, y in zip(xs, ys)
    )
    covariance = sp.Matrix([[sxx, sxy], [sxy, syy]])
    lam = min(covariance.eigenvals())
    assert sp.sympify(f["tls_residual"].split(" = ")[1]) == lam
    normal = sp.Matrix(list(sp.sympify(f["normal"].split(" = ")[1])))
    residual = covariance * normal - lam * normal
    assert residual[0].simplify() == 0
    assert residual[1].simplify() == 0

    # Plane fit z = a + b x + c y.
    px = [0, 1, 0, 1]
    py = [0, 0, 1, 1]
    pz = [1, 2, 2, 3]
    plane = topic(
        engine, "geom_least_squares_fit",
        kind="plane", xs="0, 1, 0, 1", ys="0, 0, 1, 1",
        zs="1, 2, 2, 3",
    )
    assert_checks(plane)
    f = functions(plane)
    design = sp.Matrix([[1, x, y] for x, y in zip(px, py)])
    target = sp.Matrix(pz)
    solution = (design.T * design).solve(design.T * target)
    for index, key in enumerate(("a", "b", "c")):
        assert sp.sympify(f[key].split(" = ")[1]) == solution[index]

    # Ordinary line: slope and intercept.
    line_fit = topic(
        engine, "geom_least_squares_fit",
        kind="line", xs="0, 1, 2, 3", ys="1, 3, 2, 5",
    )
    assert_checks(line_fit)
    f = functions(line_fit)
    normal = sp.Matrix([[4, sum(xs)], [sum(xs), sum(x * x for x in xs)]])
    right = sp.Matrix([sum(ys), sum(x * y for x, y in zip(xs, ys))])
    intercept, slope = normal.solve(right)
    assert sp.sympify(f["intercept"].split(" = ")[1]) == intercept
    assert sp.sympify(f["slope"].split(" = ")[1]) == slope


def _sphere_frame():
    u, v = sp.symbols("u v")
    r = sp.Matrix([
        sp.sin(u) * sp.cos(v),
        sp.sin(u) * sp.sin(v),
        sp.cos(u),
    ])
    ru = r.diff(u)
    rv = r.diff(v)
    normal = ru.cross(rv)
    unit = normal / sp.sqrt(normal.dot(normal))
    return u, v, r, ru, rv, unit


def _forms_at(r, ru, rv, unit, u, v, u0, v0):
    point_map = {u: u0, v: v0}
    ru0 = ru.subs(point_map)
    rv0 = rv.subs(point_map)
    E = sp.simplify(ru0.dot(ru0))
    F = sp.simplify(ru0.dot(rv0))
    G = sp.simplify(rv0.dot(rv0))
    ruu = r.diff(u, 2).subs(point_map)
    ruv = r.diff(u, v).subs(point_map)
    rvv = r.diff(v, 2).subs(point_map)
    n0 = unit.subs(point_map)
    e = sp.simplify(n0.dot(ruu))
    f = sp.simplify(n0.dot(ruv))
    g = sp.simplify(n0.dot(rvv))
    W = sp.simplify(E * G - F * F)
    K = sp.simplify((e * g - f * f) / W)
    H = sp.simplify((e * G - 2 * f * F + g * E) / (2 * W))
    return E, F, G, e, f, g, W, K, H


def _parse_path(entry: str) -> list[tuple[float, float]]:
    body = entry.split(" = ", 1)[1]
    return [
        (float(pair[0]), float(pair[1]))
        for pair in re.findall(r"\(([-0-9.eE+]+), ([-0-9.eE+]+)\)", body)
    ]


def test_surface_tangent_and_forms_match_sympy(engine: Engine) -> None:
    u, v, r, ru, rv, unit = _sphere_frame()
    u0, v0 = sp.pi / 2, 0
    E, F, G, e, f, g, W, K, H = _forms_at(
        r, ru, rv, unit, u, v, u0, v0
    )

    tangent = topic(engine, "geom_surface_tangent")
    assert_checks(tangent)
    tf = functions(tangent)
    assert same_point(point(tf["normal"]), sp.Tuple(1, 0, 0))
    assert tf["plane"] == "plane = x = 1"

    first = topic(engine, "geom_first_fundamental")
    assert_checks(first)
    ff = functions(first)
    for name, expected in (("E", E), ("F", F), ("G", G), ("W", W)):
        assert sp.simplify(rhs(ff[name]) - expected) == 0

    second = topic(engine, "geom_second_fundamental")
    assert_checks(second)
    sf = functions(second)
    for name, expected in (("e", e), ("f", f), ("g", g)):
        assert sp.simplify(rhs(sf[name]) - expected) == 0
    assert sf["weingarten"] == "weingarten = [[-1, 0], [0, -1]]"

    curvature = topic(engine, "geom_surface_curvature")
    assert_checks(curvature)
    assert curvature["closed_form"]
    cf = functions(curvature)
    assert sp.simplify(rhs(cf["K"]) - K) == 0
    assert sp.simplify(rhs(cf["H"]) - H) == 0
    assert cf["principal_1"] == "principal_1 = -1"
    assert cf["principal_2"] == "principal_2 = -1"
    assert cf["umbilic"] == "umbilic = yes"
    # Euler: the normal curvature in each principal direction is k_i.
    assert any(item["name_key"] == "check.geom_surface_euler" and item["ok"]
               for item in curvature["checks"])
    assert any(item["name_key"] == "check.geom_surface_lines_of_curvature"
               and item["ok"] for item in curvature["checks"])
    assert "ellipse" in next(v for k, v in cf.items()
                             if k.startswith("Dupin indicatrix"))


def test_surface_curvature_graph_and_cylinder(engine: Engine) -> None:
    u, v = sp.symbols("u v")
    f = u**2 - v**2
    r = sp.Matrix([u, v, f])
    ru = r.diff(u)
    rv = r.diff(v)
    normal = ru.cross(rv)
    unit = normal / sp.sqrt(normal.dot(normal))
    u0, v0 = sp.Integer(1), sp.Integer(0)
    E, F, G, e, f2, g, W, K, H = _forms_at(
        r, ru, rv, unit, u, v, u0, v0
    )
    native = topic(
        engine, "geom_surface_curvature",
        form="graph", f="u^2 - v^2", u0="1", v0="0",
    )
    assert_checks(native)
    assert native["closed_form"]
    got = functions(native)
    assert sp.simplify(rhs(got["K"]) - K) == 0
    assert sp.simplify(rhs(got["H"]) - H) == 0
    assert plain(native["solution"]) == "type = hyperbolic"
    assert sp.simplify(rhs(got["principal_1"]) - (H - sp.sqrt(H**2 - K))) == 0
    assert sp.simplify(rhs(got["principal_2"]) - (H + sp.sqrt(H**2 - K))) == 0
    # The curvature-line ODE and Euler's formula agree with the exact forms.
    assert any(item["name_key"] == "check.geom_surface_lines_of_curvature"
               and item["ok"] for item in native["checks"])
    assert any(item["name_key"] == "check.geom_surface_euler" and item["ok"]
               for item in native["checks"])
    assert "hyperbola" in next(v for k, v in got.items()
                               if k.startswith("Dupin indicatrix"))

    cylinder = topic(
        engine, "geom_surface_curvature",
        form="parametric", x="cos(u)", y="sin(u)", z="v", u0="0", v0="0",
    )
    assert_checks(cylinder)
    cg = functions(cylinder)
    assert plain(cylinder["solution"]) == "type = parabolic"
    assert cg["K"] == "K = 0"
    assert cg["principal_1"] == "principal_1 = -1"
    assert cg["principal_2"] == "principal_2 = 0"

    # Torus exit gate: the Gaussian curvature changes sign across the top
    # circle (K > 0 outside, K = 0 on the top, K < 0 inside).
    u, v = sp.symbols("u v", real=True)
    radius, tube = sp.Integer(2), sp.Integer(1)
    torus = sp.Matrix([
        (radius + tube * sp.cos(u)) * sp.cos(v),
        (radius + tube * sp.cos(u)) * sp.sin(v),
        tube * sp.sin(u),
    ])
    tru, trv = torus.diff(u), torus.diff(v)
    tnormal = tru.cross(trv)
    tunit = tnormal / sp.sqrt(tnormal.dot(tnormal))
    for u0, text, kind in ((sp.Integer(0), "0", "elliptic"),
                           (sp.pi / 2, "pi/2", "parabolic"),
                           (sp.pi, "pi", "hyperbolic")):
        *_, tK, tH = _forms_at(torus, tru, trv, tunit, u, v, u0, sp.Integer(0))
        native_torus = topic(
            engine, "geom_surface_curvature",
            form="parametric", x="(2+cos(u))*cos(v)",
            y="(2+cos(u))*sin(v)", z="sin(u)", u0=text, v0="0",
        )
        assert_checks(native_torus)
        tf = functions(native_torus)
        assert plain(native_torus["solution"]) == f"type = {kind}"
        assert sp.simplify(rhs(tf["K"]) - tK) == 0
        assert sp.simplify(rhs(tf["H"]) - tH) == 0


def test_surface_curves_asymptotic_directions(engine: Engine) -> None:
    native = topic(
        engine, "geom_surface_curves",
        form="graph", f="u^2 - v^2", u0="1", v0="0", theta="30",
    )
    assert_checks(native)
    f = functions(native)
    assert f["asymptotic_1"] == "asymptotic_1 = 135 deg"
    assert f["asymptotic_2"] == "asymptotic_2 = 45 deg"

    u, v = sp.symbols("u v")
    r = sp.Matrix([u, v, u**2 - v**2])
    ru = r.diff(u).subs({u: 1, v: 0})
    rv = r.diff(v).subs({u: 1, v: 0})
    normal = ru.cross(rv)
    unit = normal / sp.sqrt(normal.dot(normal))
    ruu = r.diff(u, 2).subs({u: 1, v: 0})
    ruv = r.diff(u, v).subs({u: 1, v: 0})
    rvv = r.diff(v, 2).subs({u: 1, v: 0})
    e = sp.simplify(unit.dot(ruu))
    f2 = sp.simplify(unit.dot(ruv))
    g = sp.simplify(unit.dot(rvv))
    theta = sp.pi / 6
    kn = (e * sp.cos(theta) ** 2 + 2 * f2 * sp.sin(theta) * sp.cos(theta)
          + g * sp.sin(theta) ** 2) / (
        ru.dot(ru) * sp.cos(theta) ** 2
        + 2 * ru.dot(rv) * sp.sin(theta) * sp.cos(theta)
        + rv.dot(rv) * sp.sin(theta) ** 2
    )
    assert sp.simplify(rhs(f["normal_curvature"]) - kn) == 0


def test_christoffel_matches_sympy(engine: Engine) -> None:
    u, v, r, ru, rv, unit = _sphere_frame()
    E = sp.simplify(ru.dot(ru))
    F = sp.simplify(ru.dot(rv))
    G = sp.simplify(rv.dot(rv))
    g = sp.Matrix([[E, F], [F, G]])
    ginv = g.inv()
    coords = [u, v]
    native = topic(engine, "geom_christoffel")
    assert_checks(native)
    got = functions(native)
    names = {
        (0, 0, 0): "Gamma^u_uu",
        (0, 0, 1): "Gamma^u_uv",
        (0, 1, 1): "Gamma^u_vv",
        (1, 0, 0): "Gamma^v_uu",
        (1, 0, 1): "Gamma^v_uv",
        (1, 1, 1): "Gamma^v_vv",
    }
    for (k, i, j), name in names.items():
        expected = sp.Rational(1, 2) * sum(
            ginv[k, l] * (
                g[j, l].diff(coords[i])
                + g[i, l].diff(coords[j])
                - g[i, j].diff(coords[l])
            )
            for l in range(2)
        )
        expected = sp.simplify(expected)
        assert sp.trigsimp(rhs(got[name]) - expected) == 0, name


def test_geodesics_numeric_path(engine: Engine) -> None:
    native = topic(engine, "geom_geodesics")
    assert_checks(native)
    assert not native["closed_form"]
    assert "warning.geom_geodesic_path_numeric" in native["warnings"]
    f = functions(native)
    assert f["geodesic_u"] == (
        "geodesic_u = u'' + (-cos(u)*sin(u)) v'^2 = 0"
    )
    path = _parse_path(f["path"])
    assert path
    assert abs(path[0][0] - sp.pi.evalf() / 2) < 1e-5
    assert abs(path[0][1]) < 1e-9
    for index, (pu, pv) in enumerate(path):
        t = 0.5 * index
        assert abs(pu - (sp.pi.evalf() / 2 + t)) < 1e-3
        assert abs(pv) < 1e-6
    speed_entry = next(
        entry for entry in native["functions"] if entry.startswith("speed ~ ")
    )
    assert abs(float(speed_entry.split("~", 1)[1]) - 1.0) < 1e-5
    assert any(item["name_key"] == "check.geom_geodesic_closed_form"
               and item["ok"] for item in native["checks"])
    assert any(item["name_key"] == "check.geom_geodesic_step_error"
               and item["ok"] for item in native["checks"])
    assert any(entry.startswith("closed_form = Clairaut")
               for entry in native["functions"])

    cylinder = topic(
        engine, "geom_geodesics",
        form="parametric", x="cos(u)", y="sin(u)", z="v",
        u0="0", v0="0", theta="45", steps="80",
    )
    assert_checks(cylinder)
    cg = functions(cylinder)
    assert cg["geodesic_u"] == "geodesic_u = u'' = 0"
    assert cg["geodesic_v"] == "geodesic_v = v'' = 0"
    cpath = _parse_path(cg["path"])
    for pu, pv in cpath:
        assert abs(pu - pv) < 1e-6
        assert pu >= 0.0
    # The cylinder is flat in the chart: u = t/sqrt(2), v = t/sqrt(2),
    # so the final sample is exactly (tmax/sqrt(2), tmax/sqrt(2)).
    assert abs(cpath[-1][0] - 3.0 / sp.sqrt(2).evalf()) < 1e-5
    assert abs(cpath[-1][1] - cpath[-1][0]) < 1e-6
    assert any(entry.startswith("closed_form = u = ")
               for entry in cylinder["functions"])
    assert any(item["name_key"] == "check.geom_geodesic_closed_form"
               and item["ok"] for item in cylinder["checks"])

    # A graph chart has F != 0: the equations still match Euler-Lagrange,
    # but there is no closed-form first integral to claim.
    paraboloid = topic(
        engine, "geom_geodesics",
        form="graph", f="u^2 + v^2", u0="1", v0="0",
    )
    assert_checks(paraboloid)
    assert not any(entry.startswith("closed_form")
                   for entry in paraboloid["functions"])


def test_global_surface_theory(engine: Engine) -> None:
    u, v = sp.symbols("u v", real=True)

    # Gauss-Bonnet on the unit sphere: the integrand is sin(u).
    sphere_expected = sp.integrate(
        sp.sin(u), (u, 0, sp.pi), (v, 0, 2 * sp.pi)
    )
    assert sphere_expected == 4 * sp.pi
    sphere = topic(engine, "geom_global_surface")
    assert_checks(sphere)
    assert not sphere["closed_form"]
    assert "warning.geom_gauss_bonnet_numeric" in sphere["warnings"]
    assert abs(approximate(sphere, "total_curvature ~ ")
               - float(sphere_expected)) < 1e-4

    # Gauss-Bonnet on the torus: K dA = cos(u) du dv, so the total is zero.
    torus_expected = sp.integrate(
        sp.cos(u), (u, 0, 2 * sp.pi), (v, 0, 2 * sp.pi)
    )
    assert torus_expected == 0
    torus = topic(
        engine, "geom_global_surface", case="gauss_bonnet",
        form="parametric", x="(2+cos(u))*cos(v)",
        y="(2+cos(u))*sin(v)", z="sin(u)",
        u1="0", u2="2*pi", v1="0", v2="2*pi", chi="0",
    )
    assert_checks(torus)
    assert abs(approximate(torus, "total_curvature ~ ")) < 1e-4

    # Parallel transport around a latitude circle: the holonomy is the
    # enclosed solid angle 2 pi (1 - cos(theta)).
    theta = sp.pi / 3
    solid_angle = 2 * sp.pi * (1 - sp.cos(theta))
    transport = topic(
        engine, "geom_global_surface", case="parallel_transport",
        curve_u="pi/3", curve_v="t", t0="0", t1="2*pi",
        vector_u="0", vector_v="1", steps="480",
    )
    assert_checks(transport)
    assert not transport["closed_form"]
    holonomy = abs(approximate(transport, "holonomy ~ "))
    assert abs(holonomy - float(sp.deg(solid_angle))) < 1e-2
    assert abs(approximate(transport, "norm_final ~ ")
               - approximate(transport, "norm_initial ~ ")) < 1e-9

    # The catenoid is minimal.  SymPy uses cosh^2 - sinh^2 = 1 to reduce the
    # mean-curvature numerator to zero.
    catenoid = sp.Matrix([
        sp.cosh(v) * sp.cos(u), sp.cosh(v) * sp.sin(u), v
    ])
    cru, crv = catenoid.diff(u), catenoid.diff(v)
    normal = cru.cross(crv)
    cE, cF, cG = cru.dot(cru), cru.dot(crv), crv.dot(crv)
    cA = normal.dot(cru.diff(u))
    cB = normal.dot(cru.diff(v))
    cC = normal.dot(crv.diff(v))
    assert sp.simplify(cA * cG - 2 * cB * cF + cC * cE) == 0
    minimal = topic(
        engine, "geom_global_surface", case="minimal_surface",
        form="parametric", x="cosh(v)*cos(u)", y="cosh(v)*sin(u)",
        z="v", u1="0", u2="2*pi", v1="-1", v2="1",
    )
    assert_checks(minimal)
    assert functions(minimal)["minimal"] == "minimal = yes"
    assert "warning.geom_minimal_numeric" in minimal["warnings"]

    # Scherk's graph satisfies the minimal-surface equation exactly.
    x, y = sp.symbols("x y", real=True)
    graph = sp.log(sp.cos(x) / sp.cos(y))
    fx, fy = sp.diff(graph, x), sp.diff(graph, y)
    pde = (
        (1 + fy**2) * sp.diff(graph, x, 2)
        - 2 * fx * fy * sp.diff(graph, x, y)
        + (1 + fx**2) * sp.diff(graph, y, 2)
    )
    assert sp.simplify(pde) == 0
    scherk = topic(
        engine, "geom_global_surface", case="minimal_surface",
        form="graph", f="log(cos(u)/cos(v))",
        u1="-0.5", u2="0.5", v1="-0.5", v2="0.5",
    )
    assert_checks(scherk)
    assert functions(scherk)["minimal"] == "minimal = yes"

    # The sphere and the paraboloid are not minimal.
    not_minimal = topic(
        engine, "geom_global_surface", case="minimal_surface"
    )
    assert_checks(not_minimal)
    assert functions(not_minimal)["minimal"] == "minimal = no"
    assert functions(not_minimal)["H"] == "H = -1"

    paraboloid = topic(
        engine, "geom_global_surface", case="minimal_surface",
        form="graph", f="x^2 + y^2", u1="-1", u2="1", v1="-1", v2="1",
    )
    assert_checks(paraboloid)
    assert functions(paraboloid)["minimal"] == "minimal = no"

    bad_curve = topic(
        engine, "geom_global_surface", case="parallel_transport",
        curve_u="u",
    )
    assert not bad_curve["ok"]
    assert bad_curve["error_code"] == "geom_curve_parameter"

    malformed_curve = topic(
        engine, "geom_global_surface", case="parallel_transport",
        curve_u="sin(",
    )
    assert not malformed_curve["ok"]
    assert malformed_curve["error_code"] == "geom_bad_expression"

    unknown = topic(engine, "geom_global_surface", case="bogus")
    assert not unknown["ok"]
    assert unknown["error_code"] == "geom_unknown_case"


def test_implicit_surface_tangent_matches_sympy(engine: Engine) -> None:
    x, y, z = sp.symbols("x y z", real=True)
    surface = z - x**2 - y**2
    point = (1, 1, 2)
    native = topic(
        engine, "geom_surface_tangent",
        form="implicit", f="z - x^2 - y^2",
        x0=point[0], y0=point[1], z0=point[2],
    )
    assert_checks(native)
    f = functions(native)
    gradient = sp.Matrix([
        sp.diff(surface, variable) for variable in (x, y, z)
    ]).subs({x: point[0], y: point[1], z: point[2]})
    normal = sp.Matrix(list(sp.sympify(f["normal"].split(" = ")[1])))
    assert normal == gradient
    unit = sp.Matrix(list(sp.sympify(f["unit_normal"].split(" = ")[1])))
    assert sp.simplify(unit - gradient / gradient.norm()) == sp.zeros(3, 1)
    # Both reported tangent directions are orthogonal to the gradient.
    for key in ("tangent_1", "tangent_2"):
        direction = sp.Matrix(list(sp.sympify(f[key].split(" = ")[1])))
        assert sp.simplify(gradient.dot(direction)) == 0

    off = topic(
        engine, "geom_surface_tangent",
        form="implicit", f="x^2 + y^2 + z^2 - 1",
        x0=2, y0=0, z0=0,
    )
    assert not off["ok"]
    assert off["error_code"] == "geom_point_not_on_surface"


def test_surface_failures(engine: Engine) -> None:
    singular = topic(
        engine, "geom_surface_tangent",
        form="parametric", x="0", y="0", z="0",
    )
    assert not singular["ok"]
    assert singular["error_code"] == "geom_singular_surface"

    unknown = topic(engine, "geom_surface_tangent", form="bogus")
    assert not unknown["ok"]
    assert unknown["error_code"] == "geom_unknown_surface_form"

    bad = topic(engine, "geom_surface_tangent", form="graph", f="u^")
    assert not bad["ok"]
    assert bad["error_code"] == "geom_bad_expression"

    steps = topic(
        engine, "geom_geodesics",
        form="graph", f="u^2 + v^2", steps="2",
    )
    assert not steps["ok"]
    assert steps["error_code"] == "geom_bad_parameter"


def line2_coefficients(entry: str) -> tuple[sp.Expr, sp.Expr, sp.Expr]:
    body = entry.split(" = ", 1)[1].removesuffix(" = 0")
    match = re.fullmatch(r"\s*(\S+) x \+ (\S+) y \+ (\S+)\s*", body)
    assert match, entry
    return tuple(sp.sympify(part) for part in match.groups())


def _parse_pairs(entry: str) -> list[sp.Tuple]:
    return [
        sp.Tuple(sp.sympify(a), sp.sympify(b))
        for a, b in re.findall(r"\(([^,()]+), ([^,()]+)\)", entry)
    ]


def _parse_triangles(entry: str) -> list[tuple[int, int, int]]:
    return [
        tuple(int(v) for v in body.split(","))
        for body in re.findall(r"\(([^()]+)\)", entry)
    ]


def test_projective_2d_matches_sympy(engine: Engine) -> None:
    H = sp.Matrix([[2, 0, 1], [0, 2, 1], [0, 0, 1]])
    native = topic(
        engine, "geom_projective_2d",
        h="2, 0, 1, 0, 2, 1, 0, 0, 1", p="1, 1",
        line="1, -1, 0", points="0,0; 1,0; 2,0; 3,0",
    )
    assert_checks(native)
    f = functions(native)

    image = H * sp.Matrix([1, 1, 1])
    expected = sp.Tuple(image[0] / image[2], image[1] / image[2])
    assert same_point(point(f["point_image"]), expected)

    inverse = sp.sympify(f["inverse"].split(" = ", 1)[1])
    assert inverse == H.inv().tolist()

    line = sp.Matrix([1, -1, 0])
    expected_line = H.inv().T * line
    got_line = sp.Matrix(line2_coefficients(f["line_image"]))
    # Lines are homogeneous: the coefficients agree up to a common scale.
    ratios = [
        got_line[i] / expected_line[i]
        for i in range(3)
        if expected_line[i] != 0
    ]
    assert all(sp.simplify(r - ratios[0]) == 0 for r in ratios)

    # The cross ratio of four collinear points is a projective invariant.
    p1, p2, p3, p4 = (sp.Rational(v) for v in (0, 1, 2, 3))
    cross = ((p3 - p1) / (p3 - p2)) / ((p4 - p1) / (p4 - p2))
    assert sp.simplify(rhs(f["cross_ratio"]) - cross) == 0
    assert sp.simplify(rhs(f["cross_ratio_image"]) - cross) == 0

    # Four point correspondences recover the same homography exactly.
    H0 = sp.Matrix([
        [2, 0, 1],
        [0, 3, 2],
        [sp.Rational(1, 2), sp.Rational(1, 4), 1],
    ])
    src_points = [(0, 0), (1, 0), (0, 1), (1, 1)]
    dst_points = []
    for x, y in src_points:
        q = H0 * sp.Matrix([x, y, 1])
        dst_points.append((q[0] / q[2], q[1] / q[2]))
    recovered = topic(
        engine, "geom_projective_2d", givens="correspondences",
        src="; ".join(f"{x},{y}" for x, y in src_points),
        dst="; ".join(f"{a},{b}" for a, b in dst_points),
    )
    assert_checks(recovered)
    rf = functions(recovered)
    assert rf["givens"] == "givens = correspondences"
    got_h = sp.Matrix(sp.sympify(rf["H"].split(" = ", 1)[1]))
    assert sp.simplify(got_h - H0) == sp.zeros(3, 3)
    for (x, y), (a, b) in zip(src_points, dst_points):
        q = got_h * sp.Matrix([x, y, 1])
        assert sp.simplify(q[0] * b - q[1] * a) == 0
        assert sp.simplify(q[0] - a * q[2]) == 0
        assert sp.simplify(q[1] - b * q[2]) == 0

    degenerate = topic(
        engine, "geom_projective_2d", givens="correspondences",
        src="0,0; 0,0; 1,1; 0,1", dst="0,0; 1,0; 1,1; 0,1",
    )
    assert not degenerate["ok"]
    assert degenerate["error_code"] == "geom_degenerate_correspondence"

    # Polarity with respect to the unit circle.
    C = sp.Matrix([[1, 0, 0], [0, 1, 0], [0, 0, -1]])
    P = sp.Matrix([1, 1, 1])
    line = sp.Matrix([1, 0, 0])
    dual = topic(engine, "geom_projective_2d", case="duality")
    assert_checks(dual)
    df = functions(dual)
    assert df["case"] == "case = duality"
    assert sp.Matrix(sp.sympify(df["polar"].split(" = ", 1)[1])) == C * P
    assert sp.Matrix(sp.sympify(df["pole"].split(" = ", 1)[1])) == (
        C.inv() * line
    )
    assert sp.Matrix(sp.sympify(df["dual_conic"].split(" = ", 1)[1])) == (
        C.adjugate()
    )
    assert sp.simplify(C.adjugate() * C - C.det() * sp.eye(3)) == sp.zeros(3, 3)

    singular = topic(
        engine, "geom_projective_2d", h="1, 0, 0, 0, 1, 0, 0, 0, 0",
    )
    assert not singular["ok"]
    assert singular["error_code"] == "geom_bad_matrix"


def test_barycentric_matches_sympy(engine: Engine) -> None:
    A = sp.Matrix([0, 0])
    B = sp.Matrix([1, 0])
    C = sp.Matrix([0, 1])
    P = sp.Matrix([sp.Rational(1, 4), sp.Rational(1, 4)])
    beta, gamma = sp.Matrix.hstack(B - A, C - A).solve(P - A)
    alpha = 1 - beta - gamma

    native = topic(engine, "geom_barycentric")
    assert_checks(native)
    f = functions(native)
    for name, expected in (("alpha", alpha), ("beta", beta), ("gamma", gamma)):
        assert sp.sympify(f[name].split(" = ", 1)[1]) == expected
    assert f["class"] == "class = inside"

    # The signed areas reproduce the barycentric coordinates.
    def area2(p, q, r):
        return sp.Matrix.hstack(q - p, r - p).det()

    base = area2(A, B, C)
    assert sp.simplify(rhs(f["area_pbc"]) * 2 / base - alpha) == 0
    assert sp.simplify(rhs(f["area_pca"]) * 2 / base - beta) == 0
    assert sp.simplify(rhs(f["area_pab"]) * 2 / base - gamma) == 0

    # Trilinears are the barycentrics divided by the opposite side lengths.
    side_a = sp.sqrt(2)
    side_b = sp.Integer(1)
    side_c = sp.Integer(1)
    assert sp.simplify(rhs(f["side_a"]) - side_a) == 0
    tri = [
        sp.sympify(part)
        for part in f["trilinear"].split(" = ", 1)[1].strip("()").split(" : ")
    ]
    assert sp.simplify(side_a * tri[0] - alpha) == 0
    assert sp.simplify(side_b * tri[1] - beta) == 0
    assert sp.simplify(side_c * tri[2] - gamma) == 0
    assert sp.simplify(
        side_a * tri[0] + side_b * tri[1] + side_c * tri[2] - 1
    ) == 0

    incenter = topic(
        engine, "geom_barycentric", case="trilinear", tri="1:1:1",
    )
    assert_checks(incenter)
    inf = functions(incenter)
    assert inf["case"] == "case = trilinear"
    assert same_point(
        point(inf["point"]),
        sp.Tuple(
            1 / (side_a + side_b + side_c),
            1 / (side_a + side_b + side_c),
        ),
    )

    outside = topic(engine, "geom_barycentric", p="2, 2")
    assert_checks(outside)
    assert functions(outside)["class"] == "class = outside"

    edge = topic(engine, "geom_barycentric", p="1/2, 0")
    assert_checks(edge)
    assert functions(edge)["class"] == "class = on edge AB"

    weights = topic(
        engine, "geom_barycentric", case="weights", weights="2, 3, 5",
    )
    assert_checks(weights)
    wf = functions(weights)
    assert sp.sympify(wf["alpha"].split(" = ")[1]) == sp.Rational(1, 5)
    assert sp.sympify(wf["beta"].split(" = ")[1]) == sp.Rational(3, 10)
    assert sp.sympify(wf["gamma"].split(" = ")[1]) == sp.Rational(1, 2)
    assert "warning.geom_weights_normalized" in weights["warnings"]

    degenerate = topic(
        engine, "geom_barycentric", a="0, 0", b="1, 1", c="2, 2",
    )
    assert not degenerate["ok"]
    assert degenerate["error_code"] == "geom_degenerate_triangle"


def test_resultant_matches_sympy(engine: Engine) -> None:
    x, y = sp.symbols("x y")
    native = topic(engine, "geom_resultant_elim")
    assert_checks(native)
    assert sp.sympify(functions(native)["resultant"].split(" = ")[1]) == (
        sp.resultant(x**2 - 1, x - 2, x)
    )

    shared = topic(engine, "geom_resultant_elim", p="x^2 - 1", q="x - 1")
    assert_checks(shared)
    sf = functions(shared)
    assert sp.sympify(sf["resultant"].split(" = ")[1]) == 0
    assert sf["common_roots"] == "common_roots = 1"

    elimination = topic(engine, "geom_resultant_elim", p="x^2 + y", q="x + 1")
    assert_checks(elimination)
    expected = sp.expand(sp.resultant(x**2 + y, x + 1, x))
    got = sp.sympify(functions(elimination)["resultant"].split(" = ")[1])
    assert sp.simplify(got - expected) == 0

    higher = topic(engine, "geom_resultant_elim", p="x^3 - 1", q="x^2 - 1")
    assert_checks(higher)
    assert sp.sympify(functions(higher)["resultant"].split(" = ")[1]) == 0

    coprime = topic(engine, "geom_resultant_elim", p="x^2 + 1", q="x^2 - 1")
    assert_checks(coprime)
    assert sp.sympify(functions(coprime)["resultant"].split(" = ")[1]) == (
        sp.resultant(x**2 + 1, x**2 - 1, x)
    )

    t = sp.symbols("t")
    cusp = topic(
        engine, "geom_resultant_elim", case="implicitize",
        x_expr="t^2", y_expr="t^3",
    )
    assert_checks(cusp)
    cf = functions(cusp)
    assert cf["case"] == "case = implicitize"
    expected = sp.expand(sp.resultant(x - t**2, y - t**3, t))
    assert sp.expand(rhs(cf["implicit"]) - expected) == 0

    nonpolynomial = topic(
        engine, "geom_resultant_elim", case="implicitize",
        x_expr="sin(t)", y_expr="t^2",
    )
    assert not nonpolynomial["ok"]
    assert nonpolynomial["error_code"] == "geom_bad_polynomial"


def test_bezier_spline_matches_sympy(engine: Engine) -> None:
    points = [(0, 0), (1, 2), (2, 2), (3, 0)]
    t = sp.symbols("t")
    n = len(points) - 1
    bx = sum(
        sp.binomial(n, i) * t**i * (1 - t) ** (n - i) * points[i][0]
        for i in range(n + 1)
    )
    by = sum(
        sp.binomial(n, i) * t**i * (1 - t) ** (n - i) * points[i][1]
        for i in range(n + 1)
    )
    half = sp.Rational(1, 2)

    native = topic(engine, "geom_bezier_spline")
    assert_checks(native)
    assert not native["closed_form"]
    f = functions(native)
    assert same_point(point(f["point"]), sp.Tuple(bx.subs(t, half), by.subs(t, half)))
    assert same_point(
        point(f["derivative"]),
        sp.Tuple(bx.diff(t).subs(t, half), by.diff(t).subs(t, half)),
    )
    assert same_point(
        point(f["second_derivative"]),
        sp.Tuple(bx.diff(t, 2).subs(t, half), by.diff(t, 2).subs(t, half)),
    )
    assert same_point(point(f["start"]), sp.Tuple(0, 0))
    assert same_point(point(f["end"]), sp.Tuple(3, 0))

    length_entry = next(
        entry for entry in native["functions"] if entry.startswith("arc_length ~ ")
    )
    got_length = float(length_entry.split("~", 1)[1])
    speed = sp.sqrt(bx.diff(t) ** 2 + by.diff(t) ** 2)
    expected_length = float(sp.Integral(speed, (t, 0, 1)).evalf())
    assert abs(got_length - expected_length) < 1e-4

    def curvature_at(tt) -> sp.Expr:
        dx = bx.diff(t).subs(t, tt)
        dy = by.diff(t).subs(t, tt)
        ddx = bx.diff(t, 2).subs(t, tt)
        ddy = by.diff(t, 2).subs(t, tt)
        return sp.simplify(
            (dx * ddy - dy * ddx) / (dx**2 + dy**2) ** sp.Rational(3, 2)
        )

    for key, tt in (
        ("curvature", half),
        ("curvature_start", sp.Integer(0)),
        ("curvature_end", sp.Integer(1)),
    ):
        assert sp.simplify(rhs(f[key]) - curvature_at(tt)) == 0

    line = topic(engine, "geom_bezier_spline", points="0,0; 3,4", t="1/2")
    assert_checks(line)
    lf = functions(line)
    assert lf["arc_length ~ 5"] == "arc_length ~ 5"
    assert lf["chord ~ 5"] == "chord ~ 5"

    degenerate = topic(
        engine, "geom_bezier_spline", points="0,0; 0,0; 1,1", t="1/2",
    )
    assert_checks(degenerate)
    assert functions(degenerate)["curvature_start"] == "curvature_start = undefined"
    assert "warning.geom_bezier_curvature_undefined" in degenerate["warnings"]

    bad = topic(engine, "geom_bezier_spline", points="0,0; 3,4", t="2")
    assert not bad["ok"]
    assert bad["error_code"] == "geom_bad_parameter"


def control_points(entry: str) -> list[sp.Tuple]:
    """The (x, y) tuples of a `control = ...` style function entry."""
    return [
        sp.sympify(piece.replace("^", "**"))
        for piece in re.findall(r"\(([^()]*)\)", entry.split(" = ", 1)[1])
    ]


def scipy_curve(knots, controls, degree, weights=None):
    """A float BSpline of the homogeneous coordinates, divided by w."""
    np = pytest.importorskip("numpy")
    from scipy.interpolate import BSpline

    points = np.array(controls, dtype=float)
    if weights is None:
        return (
            BSpline(knots, points[:, 0], degree),
            BSpline(knots, points[:, 1], degree),
            None,
        )
    weights = np.array(weights, dtype=float)
    homogeneous = np.column_stack([points * weights[:, None], weights])
    return (
        BSpline(knots, homogeneous[:, 0], degree),
        BSpline(knots, homogeneous[:, 1], degree),
        BSpline(knots, homogeneous[:, 2], degree),
    )


def evaluate(curve, t_value: float) -> tuple[float, float]:
    x_curve, y_curve, w_curve = curve
    if w_curve is None:
        return float(x_curve(t_value)), float(y_curve(t_value))
    weight = float(w_curve(t_value))
    return float(x_curve(t_value)) / weight, float(y_curve(t_value)) / weight


def test_bspline_nurbs_match_scipy(engine: Engine) -> None:
    pytest.importorskip("scipy")

    points = [(0, 0), (1, 2), (2, 2), (3, 0)]
    knots = [0.0, 0.0, 0.0, 0.5, 1.0, 1.0, 1.0]
    native = topic(
        engine,
        "geom_bezier_spline",
        points="0,0; 1,2; 2,2; 3,0",
        degree="2",
        knots="0,0,0,1/2,1,1,1",
        t="1/3",
    )
    assert_checks(native)
    f = functions(native)
    assert f["degree"] == "degree = 2"
    curve = scipy_curve(knots, points, 2)
    for entry, expected in (
        ("point", evaluate(curve, 1 / 3)),
        ("derivative", evaluate(
            (curve[0].derivative(), curve[1].derivative(), None), 1 / 3)),
        ("second_derivative", evaluate(
            (curve[0].derivative(2), curve[1].derivative(2), None), 1 / 3)),
    ):
        got = point(f[entry])
        assert abs(float(got[0]) - expected[0]) < 1e-9
        assert abs(float(got[1]) - expected[1]) < 1e-9
    assert f["basis"] == "basis = 1/9, 2/3, 2/9, 0"
    assert f["basis_grid"].startswith("basis_grid = 0, ")

    # Clamped cubic with one interior knot.
    cubic_points = [(0, 0), (1, 2), (2, 2), (3, 0), (4, 1)]
    cubic_knots = [0, 0, 0, 0, 0.5, 1, 1, 1, 1]
    cubic = topic(
        engine,
        "geom_bezier_spline",
        points="0,0; 1,2; 2,2; 3,0; 4,1",
        degree="3",
        knots="0,0,0,0,1/2,1,1,1,1",
        t="3/4",
    )
    assert_checks(cubic)
    cf = functions(cubic)
    cubic_curve = scipy_curve(cubic_knots, cubic_points, 3)
    got = point(cf["point"])
    want = evaluate(cubic_curve, 0.75)
    assert abs(float(got[0]) - want[0]) < 1e-9
    assert abs(float(got[1]) - want[1]) < 1e-9

    # Rational quadratic through SymPy and SciPy: point (2, 4/3) at t = 1/2.
    nurbs = topic(
        engine,
        "geom_bezier_spline",
        points="0,0; 2,2; 4,0",
        degree="2",
        weights="1,2,1",
        t="1/2",
    )
    assert_checks(nurbs)
    nf = functions(nurbs)
    assert nf["point"] == "point = (2, 4/3)"
    assert nf["weights"] == "weights = 1, 2, 1"
    rational = scipy_curve([0, 0, 0, 1, 1, 1], [(0, 0), (2, 2), (4, 0)], 2,
                           weights=[1, 2, 1])
    got = point(nf["point"])
    want = evaluate(rational, 0.5)
    assert abs(float(got[0]) - want[0]) < 1e-12
    assert abs(float(got[1]) - want[1]) < 1e-12
    # The derivative of a rational curve is (A' w - A w') / w^2.
    homogeneous = scipy_curve([0, 0, 0, 1, 1, 1], [(0, 0), (2, 2), (4, 0)], 2,
                              weights=[1, 2, 1])
    wx = homogeneous[2]
    expected_d = (
        (homogeneous[0].derivative()(0.5) * wx(0.5)
         - homogeneous[0](0.5) * wx.derivative()(0.5)) / wx(0.5) ** 2,
        (homogeneous[1].derivative()(0.5) * wx(0.5)
         - homogeneous[1](0.5) * wx.derivative()(0.5)) / wx(0.5) ** 2,
    )
    derivative = point(nf["derivative"])
    assert abs(float(derivative[0]) - expected_d[0]) < 1e-12
    assert abs(float(derivative[1]) - expected_d[1]) < 1e-12

    # Knot insertion: the inserted control polygon is the same curve.
    inserted = topic(
        engine,
        "geom_bezier_spline",
        points="0,0; 1,2; 2,2; 3,0",
        degree="2",
        knots="0,0,0,1/2,1,1,1",
        t="1/3",
        insert="1/4",
    )
    assert_checks(inserted)
    inf = functions(inserted)
    inserted_knots = [float(value) for value in rhs(inf["inserted_knots"])]
    inserted_controls = [
        (float(pair[0]), float(pair[1]))
        for pair in control_points(inf["inserted_control"])
    ]
    inserted_curve = scipy_curve(inserted_knots, inserted_controls, 2)
    for probe in (0.0, 1 / 3, 0.5, 1.0):
        assert evaluate(inserted_curve, probe) == pytest.approx(
            evaluate(curve, probe), abs=1e-12
        )

    # Degree elevation: the elevated Bezier segment reproduces C(1/2).
    elevated = topic(
        engine, "geom_bezier_spline", points="0,0; 1,2; 2,2; 3,0",
        degree="3",
    )
    assert_checks(elevated)
    ef = functions(elevated)
    segment = control_points(ef["segment_control"])
    raised = control_points(ef["elevated_control"])
    assert len(raised) == len(segment) + 1
    half = sp.Rational(1, 2)
    bx = sum(
        sp.binomial(4, i) * half**i * (1 - half) ** (4 - i) * raised[i][0]
        for i in range(5)
    )
    by = sum(
        sp.binomial(4, i) * half**i * (1 - half) ** (4 - i) * raised[i][1]
        for i in range(5)
    )
    assert same_point(point(ef["point"]), sp.Tuple(bx, by))

    bad = topic(
        engine, "geom_bezier_spline", points="0,0; 1,1; 2,0", degree="2",
        knots="0,0,0,1,1",
    )
    assert not bad["ok"]
    assert bad["error_code"] == "geom_bad_data"


def test_voronoi_delaunay_matches_sympy(engine: Engine) -> None:
    native = topic(engine, "geom_voronoi_delaunay")
    assert_checks(native)
    f = functions(native)
    assert f["triangle_count"] == "triangle_count = 2"
    assert f["hull_count"] == "hull_count = 4"
    assert same_point(
        point(f["voronoi_vertices"]),
        sp.Tuple(sp.Rational(1, 2), sp.Rational(1, 2)),
    )

    sites = [sp.Tuple(0, 0), sp.Tuple(1, 0), sp.Tuple(1, 1), sp.Tuple(0, 1)]

    def incircle(a, b, c, d) -> sp.Expr:
        ax, ay = a[0] - d[0], a[1] - d[1]
        bx, by = b[0] - d[0], b[1] - d[1]
        cx, cy = c[0] - d[0], c[1] - d[1]
        return sp.Matrix([
            [ax, ay, ax**2 + ay**2],
            [bx, by, bx**2 + by**2],
            [cx, cy, cx**2 + cy**2],
        ]).det()

    triangles = _parse_triangles(f["triangles"])
    assert len(triangles) == 2
    for tri in triangles:
        a, b, c = (sites[i - 1] for i in tri)
        assert sp.simplify(incircle(a, b, c, sites[0])) >= 0
        for d in sites:
            assert sp.simplify(incircle(a, b, c, d)) >= 0

    centre = topic(
        engine, "geom_voronoi_delaunay",
        points="0,0; 4,0; 4,4; 0,4; 2,2",
    )
    assert_checks(centre)
    cf = functions(centre)
    assert cf["triangle_count"] == "triangle_count = 4"
    vertices = _parse_pairs(cf["voronoi_vertices"])
    assert len(vertices) == 4
    # The four circumcentres of the square-with-centre triangulation.
    assert set(vertices) == {
        sp.Tuple(2, 0), sp.Tuple(4, 2), sp.Tuple(2, 4), sp.Tuple(0, 2),
    }

    collinear = topic(
        engine, "geom_voronoi_delaunay", points="0,0; 1,0; 2,0",
    )
    assert not collinear["ok"]
    assert collinear["error_code"] == "geom_collinear_points"

    duplicate = topic(
        engine, "geom_voronoi_delaunay", points="0,0; 0,0; 1,1",
    )
    assert not duplicate["ok"]
    assert duplicate["error_code"] == "geom_bad_data"


def _clip_vertices(native: dict) -> list[sp.Tuple]:
    entries = [e for e in native["functions"] if re.match(r"^C\d+ = ", e)]
    return [sp.Tuple(sp.sympify(a), sp.sympify(b)) for a, b in (
        re.fullmatch(r"C\d+ = \(([^,()]+), ([^,()]+)\)", e).groups()
        for e in entries
    )]


def test_polygon_clip_matches_sutherland_hodgman(engine: Engine) -> None:
    subject = [(sp.Integer(0), sp.Integer(0)), (sp.Integer(4), sp.Integer(0)),
               (sp.Integer(4), sp.Integer(4)), (sp.Integer(0), sp.Integer(4))]
    window = [(sp.Integer(1), sp.Integer(1)), (sp.Integer(3), sp.Integer(1)),
              (sp.Integer(3), sp.Integer(3)), (sp.Integer(1), sp.Integer(3))]
    native = topic(engine, "geom_polygon_clip")
    assert_checks(native)
    f = functions(native)
    expected = _clip_polygon(subject, window)
    assert sp.simplify(_polygon_area(expected) - 4) == 0
    assert sp.simplify(_polygon_perimeter(expected) - 8) == 0
    assert f["area"] == "area = 4"
    assert f["vertices"] == "vertices = 4"
    assert f["area_ratio"] == "area_ratio = 1/4"
    assert set(_clip_vertices(native)) == set(expected)
    assert "warning.geom_clip_degenerate" not in native["warnings"]

    cases = [
        (
            [(0, 0), (4, 0), (2, 4)],
            [(1, 1), (3, 1), (3, 3), (1, 3)],
        ),
        (
            [(0, 0), (4, 0), (4, 1), (1, 1), (1, 4), (0, 4)],
            [(0, 0), (3, 0), (3, 3), (0, 3)],
        ),
        (
            [(sp.Integer(0), sp.Integer(0)),
             (sp.Rational(3, 2), sp.Integer(0)),
             (sp.Integer(0), sp.Rational(3, 2))],
            [(0, 0), (1, 0), (1, 1), (0, 1)],
        ),
    ]
    for subject_raw, window_raw in cases:
        subject = [(sp.sympify(x), sp.sympify(y)) for x, y in subject_raw]
        window = [(sp.sympify(x), sp.sympify(y)) for x, y in window_raw]
        native = topic(
            engine, "geom_polygon_clip",
            subject=_polygon_text(subject), window=_polygon_text(window),
        )
        assert_checks(native)
        f = functions(native)
        expected = _clip_polygon(subject, window)
        assert set(_clip_vertices(native)) == set(expected)
        got_area = sp.sympify(f["area"].split(" = ", 1)[1])
        assert sp.simplify(got_area - _polygon_area(expected)) == 0
        got_perimeter = sp.sympify(f["perimeter"].split(" = ", 1)[1])
        assert sp.simplify(got_perimeter - _polygon_perimeter(expected)) == 0

    # A collinear point on a window edge is not a reflex corner; the clipper
    # used to reject the whole window as non-convex.
    collinear_window = topic(
        engine, "geom_polygon_clip",
        subject="0,0; 4,0; 4,4; 0,4",
        window="0,0; 2,0; 4,0; 4,4; 0,4",
    )
    assert_checks(collinear_window)
    assert functions(collinear_window)["area"] == "area = 16"

    # Parenthesised points and exact irrational coordinates both have to
    # survive the list tokenizer.
    irrational = topic(
        engine, "geom_polygon_clip",
        subject="(0,0); (sqrt(2),0); (0,sqrt(2))",
        window="(0,0); (1,0); (1,1); (0,1)",
    )
    assert_checks(irrational)
    got_area = sp.sympify(
        functions(irrational)["area"].split(" = ", 1)[1].replace("^", "**")
    )
    assert sp.simplify(got_area - (2 * sp.sqrt(2) - 2)) == 0

    disjoint = topic(
        engine, "geom_polygon_clip",
        subject="0,0; 1,0; 1,1; 0,1", window="2,2; 4,2; 4,4; 2,4",
    )
    assert disjoint["ok"] and disjoint["verified"]
    assert "warning.geom_clip_degenerate" in disjoint["warnings"]
    assert functions(disjoint)["area"] == "area = 0"
    assert _clip_vertices(disjoint) == []

    for params, code in (
        ({"window": "0,0; 4,0; 4,4; 2,1; 0,4"}, "geom_nonconvex_window"),
        ({"subject": "0,0; 4,4; 4,0; 0,4"}, "geom_self_intersecting_polygon"),
        ({"subject": "0,0; 1,0; 2,0"}, "geom_degenerate_polygon"),
        ({"subject": "0,0; 1,0; 1"}, "geom_bad_data"),
        ({"subject": "0,0; 1,0"}, "geom_bad_data"),
    ):
        bad = topic(engine, "geom_polygon_clip", **params)
        assert not bad["ok"]
        assert bad["error_code"] == code


def _oracle_hull(
    points: list[tuple[sp.Expr, sp.Expr]],
) -> list[tuple[sp.Expr, sp.Expr]]:
    """Andrew's monotone chain in exact SymPy arithmetic."""

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

    unique = sorted(set(points), key=lambda p: (float(p[0]), float(p[1])))
    if len(unique) <= 1:
        return unique
    lower: list[tuple[sp.Expr, sp.Expr]] = []
    for p in unique:
        while len(lower) >= 2 and cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    upper: list[tuple[sp.Expr, sp.Expr]] = []
    for p in reversed(unique):
        while len(upper) >= 2 and cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def test_convex_hull_matches_monotone_chain(engine: Engine) -> None:
    raw = [(0, 0), (4, 0), (4, 4), (0, 4), (2, 2)]
    points = [(sp.Integer(x), sp.Integer(y)) for x, y in raw]
    native = topic(engine, "geom_convex_hull")
    assert_checks(native)
    assert native["closed_form"]
    f = functions(native)
    expected = _oracle_hull(points)
    got = [_parse_pairs(f[f"H{i + 1}"])[0] for i in range(len(expected))]
    assert len(got) == len(expected) == 4
    assert all(same_point(a, b) for a, b in zip(got, expected))
    assert sp.simplify(
        sp.sympify(f["hull_area"].split(" = ")[1].replace("^", "**")) - 16
    ) == 0
    assert sp.simplify(
        sp.sympify(f["hull_perimeter"].split(" = ")[1].replace("^", "**")) - 16
    ) == 0
    assert f["input_points"] == "input_points = 5"
    assert f["hull_vertices"] == "hull_vertices = 4"
    assert native["warnings"] == []

    symbolic = topic(engine, "geom_convex_hull", points="0,0; pi,0; 0,pi")
    assert_checks(symbolic)
    sf = functions(symbolic)
    area = sp.sympify(
        sf["hull_area"].split(" = ")[1].replace("^", "**"),
        locals={"pi": sp.pi},
    )
    perimeter = sp.sympify(
        sf["hull_perimeter"].split(" = ")[1].replace("^", "**"),
        locals={"pi": sp.pi},
    )
    assert sp.simplify(area - sp.pi**2 / 2) == 0
    assert sp.simplify(perimeter - (sp.pi * sp.sqrt(2) + 2 * sp.pi)) == 0

    # Coordinates that differ by less than one ulp of their magnitude must
    # stay distinct: sorting or measuring the bounding box in double used to
    # drop an extreme point or reject the correct area.
    close = topic(
        engine, "geom_convex_hull",
        points="100000000+1/100000000,0; 100000000,1; 100000000,-1",
    )
    assert_checks(close)
    assert functions(close)["hull_area"] == "hull_area = 1/100000000"

    close_collinear = topic(
        engine, "geom_convex_hull",
        points=(
            "20000000000000001/200000000,0; "
            "100000000000000003/1000000000,0; "
            "99999999999999999/1000000000,0; "
            "49999999999999997/500000000,0; "
            "25000000000000001/250000000,0; 100000000,0"
        ),
    )
    assert_checks(close_collinear)
    assert "warning.geom_hull_collinear" in close_collinear["warnings"]
    assert functions(close_collinear)["hull_vertices"] == "hull_vertices = 2"
    assert (
        functions(close_collinear)["hull_perimeter"]
        == "hull_perimeter = 11/1000000000"
    )

    irrational = topic(
        engine, "geom_convex_hull", points="0,0; sqrt(2),0; 0,sqrt(2)",
    )
    assert_checks(irrational)
    assert functions(irrational)["hull_area"] == "hull_area = 1"

    collinear = topic(
        engine, "geom_convex_hull", points="0,0; 1,0; 2,0; 3,0",
    )
    assert collinear["ok"] and collinear["verified"]
    assert "warning.geom_hull_collinear" in collinear["warnings"]
    assert functions(collinear)["hull_vertices"] == "hull_vertices = 2"
    assert functions(collinear)["hull_perimeter"] == "hull_perimeter = 3"

    single = topic(engine, "geom_convex_hull", points="1,1; 1,1; 1,1")
    assert single["ok"] and single["verified"]
    assert "warning.geom_hull_degenerate" in single["warnings"]
    assert "warning.geom_hull_duplicates" in single["warnings"]
    assert functions(single)["hull_vertices"] == "hull_vertices = 1"

    duplicate = topic(
        engine, "geom_convex_hull",
        points="0,0; 4,0; 4,4; 0,4; 2,2; 4,0",
    )
    assert duplicate["ok"] and duplicate["verified"]
    assert "warning.geom_hull_duplicates" in duplicate["warnings"]
    assert functions(duplicate)["hull_area"] == "hull_area = 16"

    for params in ({"points": "0,0; 1,0"}, {"points": "0,0; 1,0; 1"}):
        bad = topic(engine, "geom_convex_hull", **params)
        assert not bad["ok"]
        assert bad["error_code"] == "geom_bad_data"


def _mesh_vertices(native: dict) -> list[tuple[float, float, float]]:
    out = []
    for entry in native["functions"]:
        match = re.fullmatch(
            r"V\d+ ~ \(([^,]+), ([^,]+), ([^,]+)\)", entry,
        )
        if match:
            out.append(tuple(float(part) for part in match.groups()))
    return out


def _mesh_faces(native: dict) -> list[tuple[int, int, int]]:
    out = []
    for entry in native["functions"]:
        match = re.fullmatch(r"F\d+ = \((\d+), (\d+), (\d+)\)", entry)
        if match:
            out.append(tuple(int(part) for part in match.groups()))
    return out


def _mesh_volume(
    verts: list[tuple[float, float, float]],
    faces: list[tuple[int, int, int]],
) -> float:
    total = 0.0
    for a, b, c in faces:
        p = verts[a - 1]
        q = verts[b - 1]
        r = verts[c - 1]
        total += (
            p[0] * (q[1] * r[2] - q[2] * r[1])
            - p[1] * (q[0] * r[2] - q[2] * r[0])
            + p[2] * (q[0] * r[1] - q[1] * r[0])
        )
    return total / 6.0


def _mesh_edges(
    faces: list[tuple[int, int, int]],
) -> dict[tuple[int, int], list[int]]:
    uses: dict[tuple[int, int], list[int]] = {}
    for face in faces:
        for k in range(3):
            a = face[k]
            b = face[(k + 1) % 3]
            key = (min(a, b), max(a, b))
            uses.setdefault(key, []).append(1 if a < b else -1)
    return uses


def test_mesh_simplification_preserves_a_closed_mesh(engine: Engine) -> None:
    native = topic(engine, "geom_mesh_simplify")
    assert native["ok"] and native["verified"]
    assert not native["closed_form"]
    assert "warning.geom_mesh_numeric" in native["warnings"]
    f = functions(native)
    assert f["faces_before"] == "faces_before = 12"
    assert f["faces_after"] == "faces_after = 8"
    assert f["vertices_before"] == "vertices_before = 8"
    assert f["vertices_after"] == "vertices_after = 6"
    assert f["target_faces"] == "target_faces = 8"
    assert f["collapses"] == "collapses = 2"

    verts = _mesh_vertices(native)
    faces = _mesh_faces(native)
    assert len(verts) == 6
    assert len(faces) == 8
    uses = _mesh_edges(faces)
    assert all(len(dirs) == 2 and dirs[0] == -dirs[1]
               for dirs in uses.values())
    assert all(1 <= v <= len(verts) for face in faces for v in face)

    volume_before = approximate(native, "volume_before")
    volume_after = approximate(native, "volume_after")
    assert abs(volume_before - 8.0) < 1e-9
    assert abs(_mesh_volume(verts, faces) - volume_after) < 1e-6
    assert volume_before * volume_after > 0
    assert all(-1.0 - 1e-9 <= c <= 1.0 + 1e-9
               for v in verts for c in v)

    octahedron = topic(
        engine, "geom_mesh_simplify",
        vertices="1,0,0; -1,0,0; 0,1,0; 0,-1,0; 0,0,1; 0,0,-1",
        faces="1,3,5; 3,2,5; 2,4,5; 4,1,5; 3,1,6; 2,3,6; 4,2,6; 1,4,6",
        target="6",
    )
    assert octahedron["ok"] and octahedron["verified"]
    assert functions(octahedron)["faces_after"] == "faces_after = 6"
    assert abs(approximate(octahedron, "volume_before") - 4.0 / 3.0) < 1e-6

    cube_faces = (
        "1,3,2; 1,4,3; 5,6,7; 5,7,8; 1,2,6; 1,6,5; 4,7,3; 4,8,7; "
        "1,5,8; 1,8,4; 2,3,7; 2,7,6"
    )

    # The unconstrained QEM optimum can lie outside the input box.  The
    # workbench promises the simplified vertices stay inside it, so the
    # candidate is clamped instead of being accepted with 25 % padding.
    perturbed = topic(
        engine, "geom_mesh_simplify",
        vertices=(
            "-1.05,-0.95,-0.95; 0.95,-1,-0.95; 1,1.05,-0.95; "
            "-1.05,1.05,-1.05; -1,-1,1.05; 0.95,-1.05,1.05; "
            "1,1.05,1.05; -1,1,1.05"
        ),
        faces=cube_faces, target="5",
    )
    assert_checks(perturbed)
    out_verts = _mesh_vertices(perturbed)
    axes = list(zip(*out_verts))
    limits = [
        (-1.05, 1.0), (-1.05, 1.05), (-1.05, 1.05),
    ]
    for values, (low, high) in zip(axes, limits):
        assert min(values) >= low - 1e-6
        assert max(values) <= high + 1e-6

    cases = [
        ({"faces": cube_faces.replace("2,7,6", "")}, "geom_open_mesh"),
        ({"faces": "3,1,2; " + cube_faces[7:]},
         "geom_inconsistent_mesh"),
        ({"faces": cube_faces + "; 1,2,3"}, "geom_nonmanifold_mesh"),
        ({"target": "2"}, "geom_bad_data"),
        ({"target": "12"}, "geom_bad_data"),
        ({"target": "7/2"}, "geom_bad_data"),
        ({"faces": cube_faces.replace("2,7,6", "2,7,9")},
         "geom_bad_data"),
        ({"vertices": "0,0,0; 1,0,0"}, "geom_bad_data"),
        ({"faces": "1,2,3"}, "geom_bad_data"),
    ]
    for params, code in cases:
        bad = topic(engine, "geom_mesh_simplify", **params)
        assert not bad["ok"], params
        assert bad["error_code"] == code, (params, bad["error_code"])


def test_scene_2d_curves_isoclines_and_phase(engine: Engine) -> None:
    curve = engine.call(
        {"mode": "geom_scene_2d", "scene": "curve", "form": "parametric",
         "x": "cos(t)", "y": "sin(t)", "var": "t", "at": 0}
    )
    assert curve["ok"], curve.get("error")
    roles = {prim["role"] for prim in curve["prims"]}
    assert {"curve", "p", "tangent", "normal"} <= roles
    assert curve["xmin"] < -1 and curve["xmax"] > 1

    evolute = engine.call(
        {"mode": "geom_scene_2d", "scene": "evolute", "form": "parametric",
         "x": "cos(t)", "y": "sin(t)", "var": "t", "at": 0}
    )
    assert evolute["ok"], evolute.get("error")
    roles = {prim["role"] for prim in evolute["prims"]}
    assert {"curve", "evolute", "osculating", "center"} <= roles

    isoclines = engine.call(
        {"mode": "geom_scene_2d", "scene": "isoclines", "field_f": "x^2+y^2",
         "m": "1", "x": "x", "y": "y"}
    )
    assert isoclines["ok"], isoclines.get("error")
    roles = {prim["role"] for prim in isoclines["prims"]}
    assert {"field", "isocline"} <= roles

    # The workbench sends the catalogue fields (`f`, `p`, `q`, `m`), not the
    # scene-prefixed aliases; both spellings must produce the same picture.
    catalogue = engine.call(
        {"mode": "geom_scene_2d", "scene": "isoclines", "f": "x^2+y^2",
         "m": "0,1,-1", "p": "1", "q": "y - x"}
    )
    assert catalogue["ok"], catalogue.get("error")
    roles = {prim["role"] for prim in catalogue["prims"]}
    assert {"field", "isocline"} <= roles
    assert sum(1 for prim in catalogue["prims"] if prim["role"] == "isocline") > 0

    phase = engine.call(
        {"mode": "geom_scene_2d", "scene": "phase", "a": 1, "b": 0,
         "c": 0, "d": -1}
    )
    assert phase["ok"], phase.get("error")
    roles = {prim["role"] for prim in phase["prims"]}
    assert {"field", "nullcline_x", "nullcline_y", "stable", "unstable"} <= roles

    for prim in phase["prims"]:
        for key in ("x", "y", "x2", "y2", "a", "b", "c"):
            if key in prim:
                assert prim[key] is None or sp.Float(prim[key]).is_finite

    nonlinear_phase = engine.call(
        {"mode": "geom_scene_2d", "scene": "phase",
         "f": "x - x*y", "g": "y - x*y", "x0": 1, "y0": 1}
    )
    assert nonlinear_phase["ok"], nonlinear_phase.get("error")
    roles = {prim["role"] for prim in nonlinear_phase["prims"]}
    assert {"field", "nullcline_x", "nullcline_y", "center",
            "stable", "unstable"} <= roles
    centre = [prim for prim in nonlinear_phase["prims"]
              if prim["role"] == "center"][0]
    assert (centre["x"], centre["y"]) == (1, 1)

    bad = engine.call(
        {"mode": "geom_scene_2d", "scene": "curve", "form": "nope"}
    )
    assert not bad["ok"]
    assert bad["error"]


def test_implicit_3d_mesh_matches_the_sphere(engine: Engine) -> None:
    """The implicit graph mode returns a mesh on F = 0 with unit normals."""
    import math

    mesh = engine.call(
        {"mode": "implicit_3d", "input": "x^2 + y^2 + z^2 - 4",
         "xmin": -3, "xmax": 3, "ymin": -3, "ymax": 3, "zmin": -3, "zmax": 3,
         "n": 20}
    )
    assert mesh["ok"], mesh.get("error")
    assert mesh["mode"] == "implicit_3d"
    assert mesh["nx"] == mesh["ny"] == mesh["nz"] == 20
    assert len(mesh["vertices"]) % 3 == 0
    assert len(mesh["normals"]) == len(mesh["vertices"])
    assert len(mesh["indices"]) % 3 == 0
    assert mesh["vertex_count"] == len(mesh["vertices"]) // 3
    assert mesh["triangle_count"] == len(mesh["indices"]) // 3
    assert mesh["triangle_count"] > 0
    assert not mesh["capped"]

    vertex_count = mesh["vertex_count"]
    worst_radius = 0.0
    worst_normal = 0.0
    for i in range(vertex_count):
        x, y, z = (mesh["vertices"][3 * i + k] for k in range(3))
        nx, ny, nz = (mesh["normals"][3 * i + k] for k in range(3))
        radius = math.sqrt(x * x + y * y + z * z)
        worst_radius = max(worst_radius, abs(radius - 2.0))
        worst_normal = max(worst_normal, abs(math.sqrt(nx * nx + ny * ny + nz * nz) - 1))
        assert -3 - 1e-9 <= x <= 3 + 1e-9
        assert -3 - 1e-9 <= y <= 3 + 1e-9
        assert -3 - 1e-9 <= z <= 3 + 1e-9
        # The outward normal of a sphere is radial; the mesh must agree.
        if radius > 1e-9:
            dot = (x * nx + y * ny + z * nz) / radius
            assert dot > 0.9
    assert worst_radius < 0.06
    assert worst_normal < 1e-9
    for index in mesh["indices"]:
        assert 0 <= index < vertex_count

    plane = engine.call(
        {"mode": "implicit_3d", "input": "z", "n": 12}
    )
    assert plane["ok"], plane.get("error")
    assert plane["triangle_count"] == 2 * 12 * 12
    assert all(abs(plane["vertices"][3 * i + 2]) < 1e-12
               for i in range(plane["vertex_count"]))

    empty = engine.call(
        {"mode": "implicit_3d", "input": "x^2 + y^2 + z^2 + 1"}
    )
    assert not empty["ok"]
    assert empty["error"] == "plot.empty_mesh"

    bad = engine.call({"mode": "implicit_3d", "input": "sin(x) + q"})
    assert not bad["ok"]
    assert bad["error"] == "plot.unsupported_form"

    capped = engine.call(
        {"mode": "implicit_3d", "input": "x^2 + y^2 + z^2 - 4",
         "n": 48, "max_triangles": 1000}
    )
    assert capped["ok"], capped.get("error")
    assert capped["capped"]
    assert capped["triangle_count"] == 1000


def test_curve_3d_samples_the_helix(engine: Engine) -> None:
    """The curve graph mode returns one numeric series on x^2 + y^2 = 1."""
    import math

    curve = engine.call(
        {"mode": "curve_3d", "input": "cos(t)", "y_expr": "sin(t)",
         "z_expr": "t", "var": "t", "t0": 0, "t1": 2 * math.pi,
         "samples": 64}
    )
    assert curve["ok"], curve.get("error")
    assert curve["mode"] == "curve_3d"
    assert curve["point_count"] == 64
    assert len(curve["curves"]) == 1
    series = curve["curves"][0]
    assert series["role"] == "primary"
    assert series["numeric_only"] is True
    assert len(series["ts"]) == len(series["xs"]) == len(series["ys"]) == len(series["zs"]) == 64
    worst_radius = 0.0
    worst_height = 0.0
    for t, x, y, z in zip(series["ts"], series["xs"], series["ys"], series["zs"]):
        worst_radius = max(worst_radius, abs(math.hypot(x, y) - 1.0))
        worst_height = max(worst_height, abs(z - t))
    assert worst_radius < 1e-9
    assert worst_height < 1e-9
    assert curve["zmin"] < 0 < 6.2 < curve["zmax"]

    pole = engine.call(
        {"mode": "curve_3d", "input": "1/t", "y_expr": "t", "z_expr": "0",
         "t0": -1, "t1": 1, "samples": 33}
    )
    assert pole["ok"], pole.get("error")
    xs = pole["curves"][0]["xs"]
    assert any(value is None for value in xs)
    assert any(value is not None for value in xs)

    bad = engine.call(
        {"mode": "curve_3d", "input": "sin(t) + q", "y_expr": "t",
         "z_expr": "0"}
    )
    assert not bad["ok"]
    assert bad["error"] == "plot.unsupported_form"

    empty = engine.call(
        {"mode": "curve_3d", "input": "t", "y_expr": "t", "z_expr": "t",
         "t0": 1, "t1": 1}
    )
    assert not empty["ok"]
    assert empty["error"] == "plot.empty_window"

    none = engine.call(
        {"mode": "curve_3d", "input": "sqrt(-1-t^2)", "y_expr": "t",
         "z_expr": "0", "t0": 0, "t1": 1}
    )
    assert not none["ok"]
    assert none["error"] == "plot.empty_curve"


def test_param_surface_3d_matches_the_sphere(engine: Engine) -> None:
    """The parametric mode returns a closed sphere with outward normals."""
    import math

    mesh = engine.call(
        {"mode": "param_surface_3d", "input": "sin(u)*cos(v)",
         "y_expr": "sin(u)*sin(v)", "z_expr": "cos(u)",
         "u0": 0, "u1": math.pi, "v0": 0, "v1": 2 * math.pi,
         "nu": 16, "nv": 24}
    )
    assert mesh["ok"], mesh.get("error")
    assert mesh["mode"] == "param_surface_3d"
    assert mesh["nu"] == 16 and mesh["nv"] == 24
    assert mesh["vertex_count"] == 17 * 25
    assert mesh["triangle_count"] == 2 * 16 * 24
    assert not mesh["u_closed"]
    assert mesh["v_closed"]
    assert len(mesh["vertices"]) == 3 * mesh["vertex_count"]
    assert len(mesh["normals"]) == len(mesh["vertices"])
    assert len(mesh["indices"]) == 3 * mesh["triangle_count"]

    worst_radius = 0.0
    worst_normal = 0.0
    min_radial = 1.0
    for i in range(mesh["vertex_count"]):
        x, y, z = (mesh["vertices"][3 * i + k] for k in range(3))
        nx, ny, nz = (mesh["normals"][3 * i + k] for k in range(3))
        if None in (x, y, z):
            continue
        radius = math.sqrt(x * x + y * y + z * z)
        worst_radius = max(worst_radius, abs(radius - 1.0))
        worst_normal = max(worst_normal, abs(math.sqrt(nx * nx + ny * ny + nz * nz) - 1.0))
        if radius > 1e-9:
            min_radial = min(min_radial, (x * nx + y * ny + z * nz) / radius)
    assert worst_radius < 1e-9
    assert worst_normal < 1e-9
    assert min_radial > 0.98
    for index in mesh["indices"]:
        assert 0 <= index < mesh["vertex_count"]

    plane = engine.call(
        {"mode": "param_surface_3d", "input": "u", "y_expr": "v",
         "z_expr": "0", "u0": 0, "u1": 1, "v0": 0, "v1": 1,
         "nu": 4, "nv": 4}
    )
    assert plane["ok"], plane.get("error")
    assert plane["triangle_count"] == 32
    assert all(abs(plane["vertices"][3 * i + 2]) < 1e-12
               for i in range(plane["vertex_count"]))
    assert all(abs(plane["normals"][3 * i + 2] - 1) < 1e-12
               for i in range(plane["vertex_count"]))

    curved = engine.call(
        {"mode": "param_surface_3d", "input": "sin(u)*cos(v)",
         "y_expr": "sin(u)*sin(v)", "z_expr": "cos(u)",
         "u0": 0, "u1": math.pi, "v0": 0, "v1": 2 * math.pi,
         "nu": 32, "nv": 32, "curvature": True}
    )
    assert curved["ok"], curved.get("error")
    assert curved["curvature_numeric"]
    assert len(curved["gaussian_curvature"]) == curved["vertex_count"]
    assert len(curved["mean_curvature"]) == curved["vertex_count"]
    ks = [v for v in curved["gaussian_curvature"] if v is not None]
    hs = [v for v in curved["mean_curvature"] if v is not None]
    assert len(ks) > 800
    assert all(abs(v - 1.0) < 1e-2 for v in ks)
    assert all(abs(v + 1.0) < 1e-2 for v in hs)

    torus = engine.call(
        {"mode": "param_surface_3d", "input": "(2+cos(u))*cos(v)",
         "y_expr": "(2+cos(u))*sin(v)", "z_expr": "sin(u)",
         "u0": 0, "u1": 2 * math.pi, "v0": 0, "v1": 2 * math.pi,
         "nu": 32, "nv": 32, "curvature": True}
    )
    assert torus["ok"], torus.get("error")
    tk = [v for v in torus["gaussian_curvature"] if v is not None]
    assert min(tk) < -0.9 and max(tk) > 0.3
    assert any(abs(v) < 1e-9 for v in tk)

    bad = engine.call(
        {"mode": "param_surface_3d", "input": "sin(u) + q", "y_expr": "v",
         "z_expr": "0"}
    )
    assert not bad["ok"]
    assert bad["error"] == "plot.unsupported_form"

    empty = engine.call(
        {"mode": "param_surface_3d", "input": "sqrt(-1-u^2)", "y_expr": "v",
         "z_expr": "0"}
    )
    assert not empty["ok"]
    assert empty["error"] == "plot.empty_mesh"

    window = engine.call(
        {"mode": "param_surface_3d", "input": "u", "y_expr": "v",
         "z_expr": "0", "u0": 1, "u1": 1}
    )
    assert not window["ok"]
    assert window["error"] == "plot.empty_window"


def test_numeric_geometry_refuses_free_symbols(engine: Engine) -> None:
    requests = [
        ("geom_polygon_clip", {"subject": "0,0; a,0; 0,1"}),
        ("geom_convex_hull", {"points": "0,0; a,0; 0,1"}),
        (
            "geom_mesh_simplify",
            {
                "vertices": "a,0,0; 0,1,0; 0,0,1; 0,0,0",
                "faces": "1,2,3; 1,3,4; 1,4,2; 2,4,3",
            },
        ),
        ("geom_transform_3d", {"kind": "matrix", "m": "a 0 0 0; 0 1 0 0; 0 0 1 0"}),
        ("geom_transform_2d", {"kind": "matrix", "a": "a"}),
        ("geom_quadratic_form", {"n": 2, "m": "a 0; 0 1"}),
        ("geom_least_squares_fit", {"xs": "0,1,a", "ys": "1,2,3"}),
    ]
    for name, params in requests:
        native = topic(engine, name, **params)
        assert not native["ok"], name
        assert native["error_code"] == "geom_bad_data", name
    # pi is a numeric constant and stays accepted.
    constant = topic(engine, "geom_convex_hull", points="0,0; pi,0; 0,pi")
    assert_checks(constant)


# ------------------------------------------------------- conic properties

CX, CY = sp.symbols("x y", real=True)


def conic_line(entry: str) -> sp.Expr:
    """Parse a printed line ``a x + b y + c = 0`` into a SymPy expression."""
    body = entry.rsplit(" = 0", 1)[0]
    for separator in (" = ", ": ", "~ "):
        if separator in body:
            body = body.split(separator, 1)[1]
    body = body.replace("^", "**")
    body = re.sub(r"\)\s*([xy])\b", r")*\1", body)
    body = re.sub(r"(?<=\d)\s+([xy])\b", r"*\1", body)
    return sp.sympify(body, locals={"x": CX, "y": CY})


def conic_point(entry: str) -> tuple[float, float]:
    body = entry.split("~", 1)[1].strip()
    first, second = body.strip("()").split(",")
    return float(first), float(second)


def test_conic_properties_elements_match_sympy(engine: Engine) -> None:
    native = topic(
        engine, "geom_conic_properties", a=1, b=0, c=4, d=0, e=0, f=-4,
    )
    assert_checks(native)
    assert len(native["steps"]) >= 5
    assert not native["closed_form"]
    # x^2/4 + y^2 = 1 has a = 2, b = 1.
    a, b = sp.Integer(2), sp.Integer(1)
    eccentricity = sp.sqrt(1 - b**2 / a**2)
    assert eccentricity == sp.sqrt(3) / 2
    assert abs(native["numeric_value"] - float(eccentricity)) < 1e-8
    f = functions(native)
    assert f["latus rectum"] == "latus rectum = 1"
    left = conic_point(next(e for e in native["functions"]
                            if e.startswith("focus_1")))
    right = conic_point(next(e for e in native["functions"]
                             if e.startswith("focus_2")))
    assert abs(left[0] + float(sp.sqrt(3))) < 1e-5
    assert abs(right[0] - float(sp.sqrt(3))) < 1e-5
    assert left[1] == 0 and right[1] == 0
    directrix_step = next(
        step for step in native["steps"]
        if step["title_key"] == "step.title.geom_conic_props_directrix")
    first_directrix = directrix_step["math"]["plain"].split("; ")[0]
    directrix = sp.solve(conic_line(first_directrix), CX)
    assert abs(float(directrix[0]) + float(4 / sp.sqrt(3))) < 1e-4

    parabola = topic(
        engine, "geom_conic_properties", a=0, b=0, c=1, d=-4, e=0, f=0,
    )
    assert_checks(parabola)
    pf = functions(parabola)
    assert any(e == "focus_1 ~ (1, 0)" for e in parabola["functions"])
    assert pf["latus rectum"] == "latus rectum = 4"
    assert pf["eccentricity"] == "eccentricity = 1"
    directrix_step = next(
        step for step in parabola["steps"]
        if step["title_key"] == "step.title.geom_conic_props_directrix")
    directrix = sp.solve(conic_line(directrix_step["math"]["plain"]), CX)
    assert directrix == [-1]


def test_conic_polar_matches_sympy(engine: Engine) -> None:
    A, B, C, D, E, F = 1, 0, 4, 0, 0, -4
    x0, y0 = sp.Integer(3), sp.Integer(0)
    native = topic(
        engine, "geom_conic_properties", a=A, b=B, c=C, d=D, e=E, f=F,
        task="polar", px=3, py=0,
    )
    assert_checks(native)
    expected = sp.expand(
        A * x0 * CX + B * (x0 * CY + CX * y0) / 2 + C * y0 * CY
        + D * (CX + x0) / 2 + E * (CY + y0) / 2 + F
    )
    got = conic_line(plain(native["solution"]))
    assert sp.expand(got - expected) == 0
    assert sp.expand(expected - (3 * CX - 4)) == 0
    assert functions(native)["F(P)"] == "F(P) = 5"

    tangent = topic(
        engine, "geom_conic_properties", a=A, b=B, c=C, d=D, e=E, f=F,
        task="polar", px=2, py=0,
    )
    assert_checks(tangent)
    line = conic_line(plain(tangent["solution"]))
    assert sp.expand(line - (2 * CX - 4)) == 0
    assert sp.solve(line, CX) == [2]


def test_conic_tangents_match_sympy(engine: Engine) -> None:
    m = sp.symbols("m", real=True)
    native = topic(
        engine, "geom_conic_properties", a=1, b=0, c=4, d=0, e=0, f=-4,
        task="tangents", px=3, py=0,
    )
    assert_checks(native)
    assert plain(native["solution"]) == "2 tangent(s) from (3, 0)"
    # A line through (3, 0) is y = m (x - 3); tangency means the discriminant
    # of x^2 + 4 y^2 - 4 vanishes.
    substituted = CX**2 + 4 * (m * (CX - 3)) ** 2 - 4
    slopes = sp.solve(sp.discriminant(substituted, CX), m)
    assert len(slopes) == 2
    f = functions(native)
    for index in (1, 2):
        line = conic_line(f[f"tangent_{index}"])
        assert sp.expand(line.subs({CX: 3, CY: 0})) == 0
        direction = sp.solve(line, CY)
        assert direction, line
        slope = sp.diff(direction[0], CX)
        assert any(sp.simplify(slope - value) == 0 for value in slopes)
    assert sp.expand(conic_line(f["contact chord"]) - (3 * CX - 4)) == 0
    centre = topic(
        engine, "geom_conic_properties", a=1, b=0, c=4, d=0, e=0, f=-4,
        task="tangents", px=0, py=0,
    )
    assert not centre["ok"]
    assert centre["error_code"] == "geom_no_real_tangents"


def test_conic_reflection_matches_sympy(engine: Engine) -> None:
    native = topic(
        engine, "geom_conic_properties", a=1, b=0, c=4, d=0, e=0, f=-4,
        task="reflection", px=2, py=0,
    )
    assert_checks(native)
    assert plain(native["solution"]) == (
        "reflection at (2, 0): the ray leaves toward focus_2")
    f = functions(native)
    # SymPy reflection of the incoming direction about the tangent normal.
    normal = sp.Matrix([4, 0])
    focus_one = sp.Matrix([-sp.sqrt(3), 0])
    focus_two = sp.Matrix([sp.sqrt(3), 0])
    point = sp.Matrix([2, 0])
    incident = (point - focus_one).normalized()
    reflected = incident - 2 * incident.dot(normal) / normal.dot(normal) * normal
    target = (focus_two - point).normalized()
    assert sp.simplify(reflected - target) == sp.zeros(2, 1)
    reported = f["reflected"].split(" = ")[1].strip("()").split(",")
    assert [float(part) for part in reported] == [-1.0, 0.0]

    parabola = topic(
        engine, "geom_conic_properties", a=0, b=0, c=1, d=-4, e=0, f=0,
        task="reflection", px=1, py=2,
    )
    assert_checks(parabola)
    assert plain(parabola["solution"]) == (
        "reflection at (1, 2): the ray leaves parallel to the axis")
    assert functions(parabola)["reflected"] == "reflected = (1, 0)"

    off = topic(
        engine, "geom_conic_properties", a=1, b=0, c=4, d=0, e=0, f=-4,
        task="reflection", px=0, py=0,
    )
    assert not off["ok"]
    assert off["error_code"] == "geom_point_off_conic"


def test_conic_properties_refuse_bad_input(engine: Engine) -> None:
    unknown = topic(engine, "geom_conic_properties", task="bogus")
    assert not unknown["ok"] and unknown["error_code"] == "geom_bad_data"
    imaginary = topic(
        engine, "geom_conic_properties", a=1, b=0, c=1, d=0, e=0, f=1,
    )
    assert not imaginary["ok"]
    assert imaginary["error_code"] == "geom_degenerate_conic"
    symbolic = topic(engine, "geom_conic_properties", a="sqrt(2)")
    assert not symbolic["ok"]
    assert symbolic["error_code"] == "geom_nonrational_coefficient"


# ------------------------------------------------------- Riemannian metrics

U, V = sp.symbols("u v", real=True)


def metric_symbols(entry: str) -> sp.Expr:
    body = entry.split(" = ", 1)[1]
    body = body.replace("^", "**")
    return sp.sympify(body, locals={"u": U, "v": V})


def riemann_components(E: sp.Expr, F: sp.Expr, G: sp.Expr):
    """Christoffel symbols, R_uvuv, K, Ricci and the scalar curvature."""
    g = sp.Matrix([[E, F], [F, G]])
    ginv = sp.simplify(g.inv())
    coords = [U, V]
    gamma = {}
    for k in range(2):
        for i in range(2):
            for j in range(2):
                total = 0
                for l in range(2):
                    total += ginv[k, l] * (
                        sp.diff(g[j, l], coords[i])
                        + sp.diff(g[i, l], coords[j])
                        - sp.diff(g[i, j], coords[l])
                    )
                gamma[(k, i, j)] = sp.simplify(total / 2)

    def christoffel(k, i, j):
        return gamma[(k, i, j)]

    def riemann(k, i, j, l):
        value = sp.diff(christoffel(k, i, l), coords[j]) - sp.diff(
            christoffel(k, i, j), coords[l])
        for m in range(2):
            value += (christoffel(k, j, m) * christoffel(m, i, l)
                      - christoffel(k, l, m) * christoffel(m, i, j))
        return sp.simplify(value)

    riemann_tensor = {(k, i, j, l): riemann(k, i, j, l)
                      for k in range(2) for i in range(2)
                      for j in range(2) for l in range(2)}
    ruvuv = sp.simplify(
        E * riemann_tensor[(0, 1, 0, 1)] + F * riemann_tensor[(1, 1, 0, 1)])
    det = sp.simplify(E * G - F * F)
    curvature = sp.simplify(ruvuv / det)

    ricci = {}
    for i in range(2):
        for l in range(2):
            value = 0
            for k in range(2):
                value += sp.diff(christoffel(k, i, l), coords[k]) - sp.diff(
                    christoffel(k, i, k), coords[l])
                for m in range(2):
                    value += (christoffel(k, k, m) * christoffel(m, i, l)
                              - christoffel(k, l, m) * christoffel(m, i, k))
            ricci[(i, l)] = sp.simplify(value)

    scalar = sp.simplify(
        ginv[0, 0] * ricci[(0, 0)] + 2 * ginv[0, 1] * ricci[(0, 1)]
        + ginv[1, 1] * ricci[(1, 1)])
    return gamma, riemann_tensor, ruvuv, curvature, ricci, scalar


def test_riemann_metric_sphere_matches_sympy(engine: Engine) -> None:
    native = topic(engine, "geom_riemann_metric")
    assert_checks(native)
    assert native["closed_form"]
    assert len(native["steps"]) == 6
    f = functions(native)
    E, F, G = sp.Integer(1), sp.Integer(0), sp.sin(U) ** 2
    gamma, _, ruvuv, curvature, ricci, scalar = riemann_components(E, F, G)
    names = {("0", "0", "0"): "Gamma^u_uu", ("0", "0", "1"): "Gamma^u_uv",
             ("0", "1", "1"): "Gamma^u_vv", ("1", "0", "0"): "Gamma^v_uu",
             ("1", "0", "1"): "Gamma^v_uv", ("1", "1", "1"): "Gamma^v_vv"}
    for (k, i, j), name in names.items():
        assert sp.simplify(metric_symbols(f[name]) - gamma[(int(k), int(i), int(j))]) == 0, name
    assert sp.simplify(metric_symbols(f["R_uvuv"]) - ruvuv) == 0
    assert sp.simplify(metric_symbols(f["K"]) - curvature) == 0
    assert sp.simplify(curvature - 1) == 0
    assert sp.simplify(metric_symbols(f["Ricci_uu"]) - ricci[(0, 0)]) == 0
    assert sp.simplify(metric_symbols(f["R_scalar"]) - scalar) == 0
    assert sp.simplify(scalar - 2) == 0
    assert abs(native["numeric_value"] - 1.0) < 1e-12


def test_riemann_metric_flat_and_hyperbolic(engine: Engine) -> None:
    flat = topic(engine, "geom_riemann_metric", guu=1, guv=0, gvv="u^2")
    assert_checks(flat)
    curvature = riemann_components(sp.Integer(1), sp.Integer(0), U**2)[3]
    assert sp.simplify(curvature) == 0
    assert functions(flat)["K"] == "K = 0"

    half = topic(engine, "geom_riemann_metric", guu="1/v^2", guv=0,
                 gvv="1/v^2")
    assert_checks(half)
    E = G = 1 / V**2
    curvature = riemann_components(E, sp.Integer(0), G)[3]
    assert sp.simplify(curvature + 1) == 0
    assert functions(half)["K"] == "K = -1"
    assert functions(half)["R_scalar"] == "R_scalar = -2"


def test_riemann_metric_with_cross_term_matches_sympy(engine: Engine) -> None:
    # A non-diagonal metric exercises g_uv in every formula.
    native = topic(engine, "geom_riemann_metric", guu=1, guv="u",
                   gvv="1 + u^2 + v^2")
    assert_checks(native)
    E = sp.Integer(1)
    F = U
    G = 1 + U**2 + V**2
    _, _, ruvuv, curvature, ricci, scalar = riemann_components(E, F, G)
    f = functions(native)
    assert sp.simplify(metric_symbols(f["K"]) - curvature) == 0
    assert sp.simplify(metric_symbols(f["R_uvuv"]) - ruvuv) == 0
    assert sp.simplify(metric_symbols(f["R_scalar"]) - scalar) == 0
    assert sp.simplify(metric_symbols(f["Ricci_uv"]) - ricci[(0, 1)]) == 0


def test_riemann_geodesic_matches_sympy(engine: Engine) -> None:
    native = topic(engine, "geom_riemann_metric", task="geodesic")
    assert_checks(native)
    assert len(native["steps"]) == 3
    u = U
    du, dv, ddu, ddv = sp.symbols("du dv ddu ddv", real=True)
    E, F, G = sp.Integer(1), sp.Integer(0), sp.sin(U) ** 2
    gamma = riemann_components(E, F, G)[0]
    # The coordinate equations of an independent Christoffel computation.
    gu = (ddu + gamma[(0, 0, 0)] * du**2 + 2 * gamma[(0, 0, 1)] * du * dv
          + gamma[(0, 1, 1)] * dv**2)
    gv = (ddv + gamma[(1, 0, 0)] * du**2 + 2 * gamma[(1, 0, 1)] * du * dv
          + gamma[(1, 1, 1)] * dv**2)
    assert sp.simplify(gu - (ddu - sp.cos(u) * sp.sin(u) * dv**2)) == 0
    assert sp.simplify(gv - (ddv + 2 * sp.cos(u) / sp.sin(u) * du * dv)) == 0
    printed = functions(native)
    assert printed["geodesic_u"].startswith(
        "geodesic_u = u'' + (-cos(u)*sin(u)) v'^2 = 0")
    assert printed["geodesic_v"].startswith(
        "geodesic_v = v'' + (2*cos(u)/sin(u)) u' v' = 0")


def test_riemann_metric_refuses_bad_input(engine: Engine) -> None:
    singular = topic(engine, "geom_riemann_metric", guu=1, guv="u", gvv=1)
    assert not singular["ok"]
    assert singular["error_code"] == "geom_singular_metric"
    foreign = topic(engine, "geom_riemann_metric", guu="x^2")
    assert not foreign["ok"] and foreign["error_code"] == "geom_bad_expression"
    unknown = topic(engine, "geom_riemann_metric", task="zap")
    assert not unknown["ok"] and unknown["error_code"] == "geom_bad_data"

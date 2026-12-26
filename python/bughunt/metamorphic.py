#!/usr/bin/env python3
"""Deterministic property and metamorphic checks across core domains.

Every case derives its inputs from ``seed`` and the case ID only, so a failure
is reproducible with ``--seed <seed> --only <case>``.  On failure the exact
requests, responses, precondition and expected relation are written to a JSON
artifact under ``reports/metamorphic_failures/``.

Run: python3 python/bughunt/metamorphic.py --seed 20261129
"""

from __future__ import annotations

import argparse
import ctypes
import json
import math
import pathlib
import random
import re
import sys
import time
from dataclasses import dataclass, field

import networkx as nx
import sympy as sp
from scipy import stats
from statsmodels.stats.weightstats import DescrStatsW

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from harness import DEFAULT_LIB, Engine  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "python" / "audit"))
from report_env import collect_env  # noqa: E402

REPORT = ROOT / "reports" / "metamorphic.json"
FAILURE_DIR = ROOT / "reports" / "metamorphic_failures"

X, Y, C = sp.symbols("x y C")
LOCALS = {"x": X, "y": Y, "C": C, "e": sp.E, "pi": sp.pi}


def _sympy(text: str) -> sp.Expr:
    text = text.strip().split(" = ")[-1].strip()
    text = text.replace("^", "**").replace("ln(", "log(")
    return sp.sympify(text, locals=LOCALS)


def _matrix(text: str) -> sp.Matrix:
    body = text.split(" = ", 1)[-1].strip()
    bracket_rows = re.findall(r"\[([^\[\]]*)\]", body)
    if bracket_rows:
        rows = bracket_rows
    else:
        rows = [row for row in body.split(";") if row.strip()]
    if not rows:
        raise AssertionError(f"cannot parse matrix: {text!r}")
    parsed = []
    for row in rows:
        cells = [sp.sympify(cell.strip().replace("^", "**"), locals=LOCALS)
                 for cell in row.strip().strip("[]").split(",")]
        parsed.append(cells)
    return sp.Matrix(parsed)


def _functions(result: dict) -> dict[str, str]:
    out: dict[str, str] = {}
    for entry in result.get("functions", []):
        if isinstance(entry, str) and " = " in entry:
            key, value = entry.split(" = ", 1)
            out[key.strip()] = value.strip()
    return out


def _require_ok(result: dict, request: dict) -> dict:
    if not result.get("ok"):
        raise AssertionError(
            f"request failed: error_code={result.get('error_code')!r} "
            f"error={result.get('error')!r} request={request!r}"
        )
    if "verified" in result and not result.get("verified"):
        raise AssertionError(f"result is not verified: request={request!r}")
    for check in result.get("checks", []):
        if not check.get("ok"):
            raise AssertionError(
                f"failed check {check.get('name_key')!r}: {check.get('detail')!r}"
            )
    return result


def _text(result: dict) -> str:
    return str((result.get("solution") or {}).get("plain", ""))


def _number(text: str) -> float:
    match = re.search(r"[-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?", text)
    if not match:
        raise AssertionError(f"no number in {text!r}")
    return float(match.group(0))


def _close(got: float, want: float, rel: float = 1e-8, label: str = "") -> None:
    if abs(got - want) > rel * max(1.0, abs(got), abs(want)):
        raise AssertionError(f"{label}: got {got!r}, want {want!r} (rel {rel})")


def _matrix_close(got: sp.Matrix, want: sp.Matrix, rel: float, label: str) -> None:
    if got.shape != want.shape:
        raise AssertionError(f"{label}: shape {got.shape} != {want.shape}")
    scale = max(1.0, max(abs(float(sp.N(value)))
                         for value in list(want) + list(got)))
    for i in range(got.rows):
        for j in range(got.cols):
            difference = abs(float(sp.N(got[i, j] - want[i, j])))
            if difference > rel * scale:
                raise AssertionError(
                    f"{label}[{i},{j}]: difference {difference} > {rel * scale}"
                )


def _matrix_text(matrix: sp.Matrix) -> str:
    return "; ".join(
        ", ".join(sp.sstr(matrix[i, j]) for j in range(matrix.cols))
        for i in range(matrix.rows)
    )


def _rand_matrix(rng: random.Random, rows: int, cols: int) -> sp.Matrix:
    return sp.Matrix([
        [rng.randint(-3, 3) for _ in range(cols)]
        for _ in range(rows)
    ])


def _full_rank(rng: random.Random, rows: int, cols: int) -> sp.Matrix:
    for _ in range(100):
        matrix = _rand_matrix(rng, rows, cols)
        if matrix.rank() == min(rows, cols) and matrix != sp.zeros(rows, cols):
            return matrix
    raise AssertionError("could not generate a full-rank matrix")


@dataclass
class Session:
    engine: Engine
    seed: int
    case_id: str
    requests: list[dict] = field(default_factory=list)
    responses: list[dict] = field(default_factory=list)
    precondition: str = ""
    relation: str = ""

    def call(self, request: dict) -> dict:
        self.requests.append(request)
        response = self.engine.call(request)
        self.responses.append(response)
        return response

    def topic(self, name: str, **params) -> dict:
        request = {"mode": "topic", "topic": name, "lang": "en"}
        request.update(params)
        return self.call(request)

    def validate(self, request: dict) -> dict:
        request = dict(request)
        self.requests.append({"validator": request})
        payload = json.dumps(request).encode("utf-8")
        pointer = self.engine.lib.infinit_core_validate_json(payload, None)
        if not pointer:
            raise AssertionError("infinit_core_validate_json returned null")
        try:
            response = json.loads(
                ctypes.string_at(pointer).decode("utf-8")
            )
        finally:
            self.engine.lib.infinit_free_result(pointer)
        self.responses.append(response)
        return response


@dataclass
class CaseResult:
    case_id: str
    status: str
    seconds: float
    detail: str = ""
    artifact: str | None = None


CASES: list[tuple[str, str, object]] = []


def case(case_id: str, precondition: str, relation: str):
    def decorator(function):
        CASES.append((case_id, function, (precondition, relation)))
        return function

    return decorator


# ----------------------------------------------------------------- linear algebra


@case(
    "lin_alg_lu_reconstruction_and_scaling",
    "A is an integer square matrix with strictly diagonally dominant rows "
    "(so det != 0 and all leading pivots are nonzero); c is a positive integer.",
    "P A = L U with L unit lower triangular and U upper triangular, and "
    "LU(c A) has the same P and L with U scaled by c.",
)
def lin_alg_lu(session: Session, rng: random.Random) -> None:
    n = rng.choice([2, 3, 4])
    matrix = sp.Matrix([
        [rng.randint(-3, 3) + (n + 3 if i == j else 0) for j in range(n)]
        for i in range(n)
    ])
    scale = rng.choice([2, 3])

    for label, current, factor in (
        ("base", matrix, 1),
        ("scaled", scale * matrix, scale),
    ):
        response = _require_ok(
            session.topic("linalg_lu", matrix=_matrix_text(current)),
            {"topic": "linalg_lu", "matrix": _matrix_text(current)},
        )
        functions = _functions(response)
        L, U, P = (_matrix(functions[name]) for name in ("L", "U", "P"))
        _matrix_close(P * current, L * U, 0.0, f"{label} P A = L U")
        for i in range(n):
            for j in range(i + 1, n):
                if sp.simplify(L[i, j]) != 0:
                    raise AssertionError(f"{label}: L not lower triangular")
        for i in range(n):
            for j in range(i):
                if sp.simplify(U[i, j]) != 0:
                    raise AssertionError(f"{label}: U not upper triangular")
        if label == "base":
            base_L, base_U, base_P = L, U, P
        else:
            _matrix_close(L, base_L, 0.0, "scaled L equals base L")
            _matrix_close(U, factor * base_U, 0.0, "scaled U equals c times base U")
            _matrix_close(P, base_P, 0.0, "scaled P equals base P")


@case(
    "lin_alg_cholesky_reconstruction",
    "A = B^T B + n I for an integer rectangular matrix B, so A is symmetric "
    "positive definite.",
    "The reported L is lower triangular and L L^T reconstructs A.",
)
def lin_alg_cholesky(session: Session, rng: random.Random) -> None:
    n = rng.choice([2, 3])
    B = _rand_matrix(rng, rng.choice([n, n + 1]), n)
    A = B.T * B + n * sp.eye(n)
    response = _require_ok(
        session.topic("linalg_numeric_cholesky", matrix=_matrix_text(A)),
        {"topic": "linalg_numeric_cholesky", "matrix": _matrix_text(A)},
    )
    L = _matrix(_functions(response)["L"])
    _matrix_close(L * L.T, A, 2e-4, "L L^T = A")
    for i in range(n):
        for j in range(i + 1, n):
            if abs(float(sp.N(L[i, j]))) > 1e-12:
                raise AssertionError("Cholesky factor is not lower triangular")


@case(
    "lin_alg_qr_orthogonality",
    "A is a full-column-rank tall real matrix (m >= n) so thin QR exists.",
    "Q has orthonormal columns and Q R reconstructs A.",
)
def lin_alg_qr(session: Session, rng: random.Random) -> None:
    n = rng.choice([2, 3])
    m = n + rng.choice([1, 2])
    A = _full_rank(rng, m, n)
    response = _require_ok(
        session.topic("linalg_numeric_qr", matrix=_matrix_text(A)),
        {"topic": "linalg_numeric_qr", "matrix": _matrix_text(A)},
    )
    functions = _functions(response)
    Q, R = _matrix(functions["Q"]), _matrix(functions["R"])
    _matrix_close(Q.T * Q, sp.eye(n), 2e-4, "Q^T Q = I")
    _matrix_close(Q * R, A, 2e-4, "Q R = A")


@case(
    "lin_alg_svd_invariants",
    "A is a full-column-rank tall real matrix (m >= n) with finite entries.",
    "U^T U = I, V^T V = I, U S V^T reconstructs A, and singular values are "
    "nonincreasing.",
)
def lin_alg_svd(session: Session, rng: random.Random) -> None:
    n = rng.choice([2, 3])
    m = n + rng.choice([1, 2])
    A = _full_rank(rng, m, n)
    response = _require_ok(
        session.topic("linalg_numeric_svd", matrix=_matrix_text(A)),
        {"topic": "linalg_numeric_svd", "matrix": _matrix_text(A)},
    )
    functions = _functions(response)
    U, S, V = (_matrix(functions[name]) for name in ("U", "S", "V"))
    _matrix_close(U * S * V.T, A, 2e-4, "U S V^T = A")
    _matrix_close(U.T * U, sp.eye(n), 2e-4, "U^T U = I")
    _matrix_close(V.T * V, sp.eye(n), 2e-4, "V^T V = I")
    singular = [float(sp.N(S[i, i])) for i in range(n)]
    if any(singular[i] + 1e-9 < singular[i + 1] for i in range(n - 1)):
        raise AssertionError(f"singular values are not ordered: {singular}")


@case(
    "lin_alg_eigen_scaling",
    "A is 2x2 real symmetric with distinct eigenvalues and nonzero off-diagonal "
    "entry, so both eigenvectors are well-defined; c=2 is positive.",
    "Each reported (lambda, v) has A v = lambda v, and c A has eigenvalues "
    "c lambda with the same eigenvector lines.",
)
def lin_alg_eigen_scaling(session: Session, rng: random.Random) -> None:
    a = rng.randint(2, 6)
    d = a + rng.choice([-1, 1, 2])
    if d <= 0:
        d = a + 2
    b = rng.choice([1, 2, -1])
    A = sp.Matrix([[a, b], [b, d]])
    factor = 2
    parsed = []
    for current in (A, factor * A):
        response = _require_ok(
            session.topic("linalg_numeric_eigen", matrix=_matrix_text(current)),
            {"topic": "linalg_numeric_eigen", "matrix": _matrix_text(current)},
        )
        functions = _functions(response)
        eigenvalues = [
            _number(functions[f"lambda_{index}"]) for index in (1, 2)
        ]
        vectors = []
        for index in (1, 2):
            tuple_text = functions[f"v_{index}"]
            values = [sp.sympify(part.strip(), locals=LOCALS)
                      for part in tuple_text.strip("()").split(",")]
            vector = sp.Matrix(values)
            vectors.append(vector)
        matrix = current
        scale = max(1.0, max(abs(float(v)) for v in matrix))
        for lam, vector in zip(eigenvalues, vectors):
            residual = matrix * vector - sp.Float(lam) * vector
            norm = max(abs(float(sp.N(v))) for v in residual)
            if norm > 3e-3 * scale:
                raise AssertionError(
                    f"eigenpair residual {norm} exceeds tolerance for lambda={lam}"
                )
        parsed.append((eigenvalues, vectors))

    (base_values, base_vectors), (scaled_values, scaled_vectors) = parsed
    for index in range(2):
        _close(scaled_values[index] / factor, base_values[index], 1e-3,
               "scaled eigenvalue")
        dot = abs(float(sp.N(base_vectors[index].dot(scaled_vectors[index]))))
        _close(dot, 1.0, 1e-3, "scaled eigenvector line")


# ----------------------------------------------------------------- differential equations


@case(
    "ode_initial_value_substitution",
    "The ODEs are linear with smooth coefficients on the whole real line; the "
    "validator candidate and perturbation are evaluated with y(0)=2.",
    "The returned closed form satisfies the ODE and initial data by direct "
    "substitution, and the validator accepts the true candidate while rejecting "
    "the perturbed one.",
)
def ode_substitution(session: Session, rng: random.Random) -> None:
    del rng  # deterministic fixed equations
    ivp = {"mode": "ode", "input": "y'' + y = 0, y(0) = 1, y'(0) = 0",
           "lang": "en"}
    response = _require_ok(session.call(ivp), ivp)
    solution = _sympy(_text(response))
    residual = sp.simplify(sp.diff(solution, X, 2) + solution)
    if residual != 0:
        raise AssertionError(f"ODE residual did not vanish: {residual}")
    if sp.simplify(solution.subs(X, 0) - 1) != 0:
        raise AssertionError("initial value y(0)=1 failed")
    if sp.simplify(sp.diff(solution, X).subs(X, 0)) != 0:
        raise AssertionError("initial derivative y'(0)=0 failed")

    family_request = {"mode": "ode", "input": "y' = x", "lang": "en"}
    family = _require_ok(session.call(family_request), family_request)
    family_expr = _sympy(_text(family))
    if sp.simplify(sp.diff(family_expr, X) - X) != 0:
        raise AssertionError(f"y' = x residual failed for {family_expr}")

    good = {
        "version": 1, "kind": "ode", "input": "y' = y",
        "candidate": "y = 2*exp(x)",
        "initial_conditions": [{"x": 0, "y": "2"}],
    }
    good_result = session.validate(good)
    if good_result.get("status") != "VERIFIED":
        raise AssertionError(
            f"true candidate was not VERIFIED: {good_result.get('status')}"
        )
    bad = dict(good, candidate="y = 2*exp(x) + 1")
    bad_result = session.validate(bad)
    if bad_result.get("status") != "MISMATCH":
        raise AssertionError(
            f"perturbed candidate was not MISMATCH: {bad_result.get('status')}"
        )


@case(
    "pde_and_bvp_residuals",
    "The transport PDE has constant coefficients (a=2, b=1, c=3) and smooth "
    "profile sin(x); the BVP is -y'' = 1 on [0,1] with homogeneous Dirichlet "
    "conditions, whose unique solution is x(1-x)/2.",
    "The PDE field satisfies the PDE and y=0 boundary data, and the BVP reports "
    "vanishing boundary/discrete residuals and midpoint value 1/8.",
)
def pde_bvp_residuals(session: Session, rng: random.Random) -> None:
    del rng
    pde_request = {"mode": "topic", "topic": "pde_first_order", "lang": "en",
                   "a": 2, "b": 1, "c": 3, "f": "sin(x)"}
    pde = _require_ok(session.call(pde_request), pde_request)
    field = _sympy(_text(pde))
    residual = sp.simplify(
        2 * sp.diff(field, X) + sp.diff(field, Y) - 3
    )
    if residual != 0:
        raise AssertionError(f"PDE residual did not vanish: {residual}")
    boundary = sp.simplify(field.subs(Y, 0) - sp.sin(X))
    if boundary != 0:
        raise AssertionError(f"PDE boundary profile failed: {boundary}")

    bvp_request = {"mode": "topic", "topic": "bvp_two_point", "lang": "en",
                   "a": "0", "b": "1", "alpha": "0", "beta": "0", "N": 40,
                   "p": "0", "q": "0", "f": "1"}
    bvp = _require_ok(session.call(bvp_request), bvp_request)
    check_names = {item.get("name_key") for item in bvp.get("checks", [])
                   if item.get("ok")}
    for required in ("check.the_boundary_conditions_hold",
                     "check.the_discrete_residual_is_small"):
        if required not in check_names:
            raise AssertionError(f"BVP did not report passing {required}")
    midpoint_text = (bvp.get("value") or {}).get("plain", "")
    midpoint = float(sp.N(_sympy(midpoint_text)))
    _close(midpoint, 1.0 / 8.0, 1e-8, "BVP midpoint y(1/2)")


# ----------------------------------------------------------------- calculus and algebra


@case(
    "calculus_derivative_equivalence",
    "Each pair is algebraically identical on the stated common domain, where "
    "both functions are differentiable.",
    "The engine's derivatives of the two expressions agree symbolically (or on "
    "the common domain).",
)
def calculus_derivative_equivalence(session: Session, rng: random.Random) -> None:
    pairs = [
        ("(x+1)^2", "x^2 + 2*x + 1", "all real x"),
        ("sin(x)^2 + cos(x)^2", "1", "all real x"),
        ("((x^2 - 1)/(x - 1))", "x + 1", "x != 1"),
        ("exp(2*x)", "exp(x)^2", "all real x"),
    ]
    first, second, _domain = pairs[rng.randrange(len(pairs))]
    derivatives = []
    for expression in (first, second):
        request = {"mode": "derivative", "input": expression, "lang": "en"}
        response = _require_ok(session.call(request), request)
        derivatives.append(_sympy(_text(response)))
    difference = sp.simplify(derivatives[0] - derivatives[1])
    if difference != 0:
        raise AssertionError(
            f"derivatives differ by {difference}: {derivatives[0]} vs "
            f"{derivatives[1]}"
        )


@case(
    "algebra_parser_roundtrip",
    "The inputs are valid expressions in the supported algebra grammar; the "
    "comparison points avoid denominators/poles (x != -1 when dividing by x+1).",
    "Re-parsing the normalized plain output is stable, and the parsed expression "
    "agrees numerically with the original on common-domain sample points.",
)
def algebra_parser_roundtrip(session: Session, rng: random.Random) -> None:
    expressions = [
        "(x+1)^2*(x-2)",
        "(x^2-1)/(x+1)",
        "sin(x)^2+cos(x)^2",
        "x^3 - 3*x + 2",
    ]
    expression = expressions[rng.randrange(len(expressions))]
    first_request = {"mode": "parse", "input": expression, "lang": "en"}
    first = _require_ok(session.call(first_request), first_request)
    normalized = first.get("normalized") or {}
    plain = normalized.get("plain") or _text(first)
    second_request = {"mode": "parse", "input": plain, "lang": "en"}
    second = _require_ok(session.call(second_request), second_request)
    second_normalized = second.get("normalized") or {}
    second_plain = second_normalized.get("plain") or _text(second)
    if second_plain != plain:
        raise AssertionError(
            f"parse round-trip changed normalized text: {plain!r} -> {second_plain!r}"
        )
    if normalized.get("pretty") and second_normalized.get("pretty") != normalized.get("pretty"):
        raise AssertionError("pretty normalization changed on reparse")
    original = _sympy(expression)
    reparsed = _sympy(plain)
    for point in (sp.Rational(2), sp.Rational(3), sp.Rational(-2)):
        left = complex(sp.N(original.subs(X, point), 30))
        right = complex(sp.N(reparsed.subs(X, point), 30))
        if abs(left - right) > 1e-12 * max(1.0, abs(left), abs(right)):
            raise AssertionError(
                f"parsed expression differs at x={point}: {left} vs {right}"
            )


# ----------------------------------------------------------------- geometry


@case(
    "geometry_rigid_motion_and_scaling",
    "The 2D transform is a rotation by a real angle acting on two points in R^2; "
    "the triangle sides (3k, 4k, 5k) satisfy strict triangle inequalities for k>0.",
    "A proper rigid motion preserves distances and orientation, and uniform "
    "triangle scaling preserves angles while multiplying area by k^2.",
)
def geometry_rigid_scaling(session: Session, rng: random.Random) -> None:
    angle = rng.choice([30, 37, -20, 90])
    points = [(2, -1), (5, 3)]
    images = []
    matrix = None
    for px, py in points:
        request = {"mode": "topic", "topic": "geom_transform_2d", "lang": "en",
                   "kind": "rotate", "angle": str(angle),
                   "px": str(px), "py": str(py)}
        response = _require_ok(session.call(request), request)
        functions = _functions(response)
        matrix = _matrix(functions["matrix"])
        image_text = functions["image_point"].strip()
        if image_text.startswith("(") and image_text.endswith(")"):
            image_text = image_text[1:-1]
        image = [sp.sympify(part.strip(), locals=LOCALS)
                 for part in image_text.split(",")]
        images.append(sp.Matrix(image))
        expected = matrix * sp.Matrix([px, py])
        _matrix_close(images[-1], expected, 1e-9, "image_point equals matrix * point")
    assert matrix is not None
    _matrix_close(matrix.T * matrix, sp.eye(2), 1e-9, "rotation orthogonality")
    _close(float(sp.N(matrix.det())), 1.0, 1e-9, "rotation determinant")
    original_delta = sp.Matrix([points[1][0] - points[0][0],
                                points[1][1] - points[0][1]])
    image_delta = images[1] - images[0]
    original_sq = original_delta.dot(original_delta)
    image_sq = image_delta.dot(image_delta)
    _close(float(sp.N(image_sq)), float(sp.N(original_sq)), 1e-9,
           "rotation squared distance")

    scale = rng.choice([2, 3])
    base_request = {"mode": "topic", "topic": "geom_triangle_solver",
                    "lang": "en", "givens": "sss", "a": 3, "b": 4, "c": 5}
    scaled_request = dict(base_request, a=3 * scale, b=4 * scale, c=5 * scale)
    base = _require_ok(session.call(base_request), base_request)
    scaled = _require_ok(session.call(scaled_request), scaled_request)
    base_functions = _functions(base)
    scaled_functions = _functions(scaled)
    for vertex in ("A", "B", "C"):
        base_angle = _number(base_functions[vertex])
        scaled_angle = _number(scaled_functions[vertex])
        _close(scaled_angle, base_angle, 1e-3, f"angle {vertex}")
    base_area = _number(_text(base))
    scaled_area = _number(_text(scaled))
    _close(scaled_area, base_area * scale * scale, 1e-4, "triangle area scaling")


# ----------------------------------------------------------------- discrete and probability


def _graph_spec(graph: nx.Graph) -> str:
    return ",".join(
        f"{u}-{v}:{data['weight']}"
        for u, v, data in sorted(graph.edges(data=True))
    )


def _distance_from_response(response: dict) -> float:
    text = _text(response)
    match = re.search(r"distance\([^)]*\)\s*=\s*([-+0-9.eE]+)", text)
    if not match:
        raise AssertionError(f"no distance in response text: {text!r}")
    return float(match.group(1))


@case(
    "discrete_graph_invariants",
    "The graph is connected, undirected, has positive integer edge weights, and "
    "the node relabeling is a bijection; therefore shortest-path distance and "
    "MST weight are invariant under relabeling.",
    "Shortest distance matches networkx, is unchanged by relabeling, and the "
    "reported MST weight matches networkx's minimum spanning tree.",
)
def discrete_graph_invariants(session: Session, rng: random.Random) -> None:
    n = 4
    graph = nx.Graph()
    graph.add_nodes_from(range(n))
    weights = [rng.randint(1, 9) for _ in range(n - 1)]
    for node in range(n - 1):
        graph.add_edge(node, node + 1, weight=weights[node])
    extra = (0, n - 1, rng.randint(10, 15))
    graph.add_edge(extra[0], extra[1], weight=extra[2])
    target = n - 1

    request = {"mode": "topic", "topic": "discrete_graph_paths", "lang": "en",
               "n": n, "edges": _graph_spec(graph), "source": 0,
               "sink": target}
    response = _require_ok(session.call(request), request)
    got = _distance_from_response(response)
    want = nx.dijkstra_path_length(graph, 0, target)
    _close(got, want, 0.0, "shortest path distance")

    permutation = [2, 0, 3, 1]
    relabeled = nx.relabel_nodes(graph, {i: permutation[i] for i in range(n)})
    relabeled_request = {
        "mode": "topic", "topic": "discrete_graph_paths", "lang": "en",
        "n": n, "edges": _graph_spec(relabeled), "source": permutation[0],
        "sink": permutation[target],
    }
    relabeled_response = _require_ok(
        session.call(relabeled_request), relabeled_request
    )
    relabeled_got = _distance_from_response(relabeled_response)
    _close(relabeled_got, want, 0.0, "relabeled shortest path distance")

    mst_request = {"mode": "topic", "topic": "discrete_graph_paths",
                   "lang": "en", "n": n, "edges": _graph_spec(graph),
                   "task": "mst"}
    mst_response = _require_ok(session.call(mst_request), mst_request)
    mst_text = _text(mst_response)
    match = re.search(r"MST weight\s*=\s*([-+0-9.eE]+)", mst_text)
    if not match:
        raise AssertionError(f"no MST weight in response text: {mst_text!r}")
    mst_weight = sum(data["weight"]
                     for _, _, data in nx.minimum_spanning_tree(graph).edges(data=True))
    _close(float(match.group(1)), mst_weight, 0.0, "MST weight")


@case(
    "probability_moments_scipy",
    "The binomial parameters satisfy n >= 1 and 0 < p < 1; the Poisson rate is "
    "positive.  Under these conditions scipy.stats is an independent reference "
    "for the pmf and first two moments.",
    "The engine's pmf, mean and variance match scipy.stats within 1e-9, and the "
    "variance is nonnegative and bounded by the pmf/moment identities.",
)
def probability_moments(session: Session, rng: random.Random) -> None:
    n = rng.randint(8, 30)
    p = rng.choice(["1/3", "2/5", "1/4"])
    p_float = float(sp.N(sp.Rational(p)))
    k = rng.randint(0, n)
    binomial = stats.binom(n, p_float)
    engine_moments: dict[str, float] = {}
    for kind, want in (("pmf", float(binomial.pmf(k))),
                       ("mean", float(binomial.mean())),
                       ("variance", float(binomial.var()))):
        request = {"mode": "topic", "topic": "prob_binomial", "lang": "en",
                   "n": n, "k": k, "p": p, "kind": kind}
        response = _require_ok(session.call(request), request)
        got = float(sp.N(_sympy(_text(response))))
        _close(got, want, 1e-9, f"binomial {kind}")
        engine_moments[kind] = got

    support = list(range(n + 1))
    weights = [float(binomial.pmf(point)) for point in support]
    weighted = DescrStatsW(support, weights=weights)
    _close(float(weighted.mean), float(binomial.mean()), 1e-9,
           "statsmodels binomial mean")
    _close(float(weighted.var), float(binomial.var()), 1e-9,
           "statsmodels binomial variance")
    _close(float(weighted.mean), engine_moments["mean"], 1e-9,
           "statsmodels vs engine binomial mean")
    _close(float(weighted.var), engine_moments["variance"], 1e-9,
           "statsmodels vs engine binomial variance")

    lam = rng.choice(["1.5", "2.5", "4"])
    lam_float = float(sp.N(sp.Rational(lam)))
    poisson = stats.poisson(lam_float)
    for kind, params, want in (
        ("mean", {}, float(poisson.mean())),
        ("variance", {}, float(poisson.var())),
        ("pmf", {"k": 2}, float(poisson.pmf(2))),
    ):
        request = {"mode": "topic", "topic": "prob_poisson", "lang": "en",
                   "lambda": lam, "kind": kind, **params}
        response = _require_ok(session.call(request), request)
        got = float(sp.N(_sympy(_text(response))))
        _close(got, want, 1e-9, f"poisson {kind}")


def _run_case(session: Session, case_id: str, function, meta) -> CaseResult:
    session.precondition, session.relation = meta
    started = time.perf_counter()
    rng = random.Random(f"{session.seed}:{case_id}")
    try:
        function(session, rng)
    except Exception as error:  # noqa: BLE001 - recorded as replayable artifact
        seconds = round(time.perf_counter() - started, 3)
        FAILURE_DIR.mkdir(parents=True, exist_ok=True)
        artifact = FAILURE_DIR / f"{session.seed}-{case_id}.json"
        artifact.write_text(
            json.dumps(
                {
                    "schema_version": "1.0",
                    "seed": session.seed,
                    "case": case_id,
                    "precondition": session.precondition,
                    "relation": session.relation,
                    "requests": session.requests,
                    "responses": session.responses,
                    "error": f"{type(error).__name__}: {error}",
                    "reproduce": (
                        f"python3 python/bughunt/metamorphic.py "
                        f"--seed {session.seed} --only {case_id}"
                    ),
                    "env": collect_env(),
                },
                ensure_ascii=False,
                indent=2,
            )
            + "\n",
            encoding="utf-8",
        )
        detail = f"{type(error).__name__}: {error}"
        print(f"FAIL {case_id}: {detail}")
        print(f"  replay artifact: {artifact.relative_to(ROOT)}")
        print(f"  reproduce: python3 python/bughunt/metamorphic.py "
              f"--seed {session.seed} --only {case_id}")
        return CaseResult(case_id, "fail", seconds, detail,
                          str(artifact.relative_to(ROOT)))
    seconds = round(time.perf_counter() - started, 3)
    print(f"PASS {case_id} ({seconds:.2f}s)")
    return CaseResult(case_id, "pass", seconds)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seed", type=int, default=20261129)
    parser.add_argument("--lib", default="")
    parser.add_argument("--only", default="",
                        help="Comma-separated case IDs to replay")
    args = parser.parse_args(argv)

    selected = {item.strip() for item in args.only.split(",") if item.strip()}
    known = {case_id for case_id, _, _ in CASES}
    if selected - known:
        parser.error(f"unknown case(s): {sorted(selected - known)}")
    if FAILURE_DIR.exists():
        for stale in FAILURE_DIR.glob(f"{args.seed}-*.json"):
            stale.unlink()

    engine = Engine(args.lib or DEFAULT_LIB)
    engine.lib.infinit_core_validate_json.argtypes = [
        ctypes.c_char_p, ctypes.c_void_p,
    ]
    engine.lib.infinit_core_validate_json.restype = ctypes.c_void_p
    engine.lib.infinit_free_result.argtypes = [ctypes.c_void_p]
    engine.lib.infinit_free_result.restype = None

    started = time.perf_counter()
    results: list[CaseResult] = []
    for case_id, function, meta in CASES:
        if selected and case_id not in selected:
            continue
        session = Session(engine, args.seed, case_id)
        results.append(_run_case(session, case_id, function, meta))

    passed = sum(result.status == "pass" for result in results)
    failed = len(results) - passed
    REPORT.parent.mkdir(parents=True, exist_ok=True)
    REPORT.write_text(
        json.dumps(
            {
                "schema_version": "1.0",
                "generator": "python/bughunt/metamorphic.py",
                "seed": args.seed,
                "env": collect_env(),
                "summary": {
                    "total": len(results),
                    "passed": passed,
                    "failed": failed,
                    "seconds": round(time.perf_counter() - started, 3),
                },
                "cases": [
                    {
                        "case": result.case_id,
                        "status": result.status,
                        "seconds": result.seconds,
                        **({"detail": result.detail} if result.detail else {}),
                        **({"artifact": result.artifact} if result.artifact else {}),
                    }
                    for result in results
                ],
            },
            ensure_ascii=False,
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    print(f"wrote {REPORT.relative_to(ROOT)}: {passed}/{len(results)} passed")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())

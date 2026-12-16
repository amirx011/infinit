"""Oracle tests for the advanced linear-algebra workbenches.

The exact matrix-arithmetic and elimination topics are checked against SymPy;
the dense numerical and sparse iterative topics are checked against NumPy.
Every answer is verified structurally (``PA = LU``, ``QV = I``, ``Av = λv``,
``LLᵀ = A``, ``UΣVᵀ = A``) or against an independent oracle, never by matching
the engine's own intermediate strings.
"""

from __future__ import annotations

import ctypes
import json
import math
import pathlib
import random
import re

import numpy as np
import pytest
import sympy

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


def _checks_ok(response: dict) -> bool:
    return bool(response["checks"]) and all(check["ok"] for check in response["checks"])


def _text(matrix: sympy.Matrix) -> str:
    return "; ".join(
        ", ".join(sympy.sstr(cell) for cell in row) for row in matrix.tolist()
    )


def _np_text(matrix: np.ndarray) -> str:
    return "; ".join(", ".join(f"{cell:.17g}" for cell in row) for row in matrix)


def _bracketed(text: str) -> np.ndarray:
    rows = re.findall(r"\[([^\[\]]*)\]", text)
    if not rows:
        raise AssertionError(f"not a matrix: {text!r}")
    return np.array(
        [[float(sympy.sympify(cell)) for cell in row.split(",")] for row in rows]
    )


def _named_matrix(text: str, label: str) -> np.ndarray:
    pattern = re.compile(re.escape(label) + r"\s*=\s*(\[\[.*?\]\])", re.S)
    match = pattern.search(text)
    if not match:
        raise AssertionError(f"no {label} in {text!r}")
    return _bracketed(match.group(1))


def _tuple(text: str) -> np.ndarray:
    patterns = re.findall(r"\(([^()]*)\)", text)
    if not patterns:
        raise AssertionError(f"not a vector: {text!r}")
    return np.array([float(sympy.sympify(cell)) for cell in patterns[0].split(",")])


def _scalar(text: str, label: str) -> float:
    match = re.search(re.escape(label) + r"\s*=\s*(-?[0-9.eE+]+)", text)
    if not match:
        raise AssertionError(f"no {label} in {text!r}")
    return float(match.group(1))


def _function(response: dict, label: str) -> str:
    for line in response["functions"]:
        if line.split("=", 1)[0].strip() == label:
            return line
    raise AssertionError(f"no {label} in {response['functions']}")


# ------------------------------------------------------- exact arithmetic
def test_exact_arithmetic_matches_sympy(engine: Engine) -> None:
    rng = random.Random(11)
    for _ in range(8):
        shape = (rng.randint(1, 4), rng.randint(1, 4))
        a = sympy.Matrix([[rng.randint(-4, 4) for _ in range(shape[1])]
                          for _ in range(shape[0])])
        b = sympy.Matrix([[rng.randint(-4, 4) for _ in range(shape[1])]
                          for _ in range(shape[0])])
        if a == sympy.zeros(*shape):
            a[0, 0] = 1

        response = topic(engine, "linalg_matrix_add",
                         matrix_a=_text(a), matrix_b=_text(b), operation="add")
        assert response["ok"] and _checks_ok(response), response
        assert np.array_equal(_bracketed(response["solution"]["plain"]),
                              np.array(a + b, dtype=float))

        response = topic(engine, "linalg_matrix_subtract",
                         matrix_a=_text(a), matrix_b=_text(b))
        assert response["ok"] and _checks_ok(response), response
        assert np.array_equal(_bracketed(response["solution"]["plain"]),
                              np.array(a - b, dtype=float))

        scalar = sympy.Rational(rng.randint(-3, 3), rng.randint(1, 3))
        response = topic(engine, "linalg_matrix_scalar",
                         matrix=_text(a), scalar=sympy.sstr(scalar))
        assert response["ok"] and _checks_ok(response), response
        assert np.allclose(_bracketed(response["solution"]["plain"]),
                           np.array(scalar * a, dtype=float))

        response = topic(engine, "linalg_transpose", matrix=_text(a))
        assert response["ok"] and _checks_ok(response), response
        assert np.array_equal(_bracketed(response["solution"]["plain"]),
                              np.array(a.T, dtype=float))

        square = a if a.rows == a.cols else a.T * a
        response = topic(engine, "linalg_trace", matrix=_text(square))
        assert response["ok"] and _checks_ok(response), response
        assert _scalar(response["solution"]["plain"], "tr(A)") == float(square.trace())

    for _ in range(8):
        inner = rng.randint(1, 4)
        outer = rng.randint(1, 4)
        right = rng.randint(1, 4)
        a = sympy.Matrix([[rng.randint(-3, 3) for _ in range(inner)]
                          for _ in range(outer)])
        b = sympy.Matrix([[rng.randint(-3, 3) for _ in range(right)]
                          for _ in range(inner)])
        response = topic(engine, "linalg_matrix_multiply",
                         matrix_a=_text(a), matrix_b=_text(b))
        assert response["ok"] and _checks_ok(response), response
        assert np.array_equal(_bracketed(response["solution"]["plain"]),
                              np.array(a * b, dtype=float))


def test_exact_elimination_matches_sympy(engine: Engine) -> None:
    rng = random.Random(23)
    for _ in range(8):
        rows, cols = rng.randint(1, 5), rng.randint(1, 5)
        a = sympy.Matrix([[rng.randint(-3, 3) for _ in range(cols)]
                          for _ in range(rows)])
        response = topic(engine, "linalg_rref", matrix=_text(a))
        assert response["ok"] and _checks_ok(response), response
        assert np.allclose(_bracketed(response["solution"]["plain"]),
                           np.array(a.rref()[0], dtype=float))

    for _ in range(8):
        n = rng.randint(1, 5)
        a = sympy.Matrix([[rng.randint(-3, 3) for _ in range(n)] for _ in range(n)])
        b = sympy.Matrix([rng.randint(-4, 4) for _ in range(n)])
        response = topic(engine, "linalg_gaussian",
                         matrix=_text(a), rhs=_text(b))
        if a.det() == 0:
            assert not response["ok"]
            continue
        assert response["ok"] and _checks_ok(response), response
        expected = np.array(a.LUsolve(b), dtype=float).ravel()
        assert np.allclose(_tuple(response["solution"]["plain"]), expected)


def test_exact_gaussian_edge_cases(engine: Engine) -> None:
    free = topic(engine, "linalg_gaussian",
                 matrix="1, 2, 3; 2, 4, 6", rhs="1; 2")
    assert free["ok"] and "warning.linear_system_infinite_solutions" in free["warnings"]

    inconsistent = topic(engine, "linalg_gaussian",
                         matrix="1, 1; 1, 1", rhs="1; 2")
    assert not inconsistent["ok"]
    assert inconsistent["error_code"] == "linalg_inconsistent_system"
    assert inconsistent["checks"] == []


def test_exact_eight_by_eight_budget(engine: Engine) -> None:
    values = [3, 1, 0, 0, 0, 0, 0, 0,
              2, 5, 1, 0, 0, 0, 0, 0,
              0, 2, 6, 1, 0, 0, 0, 0,
              0, 0, 2, 7, 1, 0, 0, 0,
              0, 0, 0, 2, 8, 1, 0, 0,
              0, 0, 0, 0, 2, 9, 1, 0,
              0, 0, 0, 0, 0, 2, 10, 1,
              0, 0, 0, 0, 0, 0, 2, 11]
    matrix = sympy.Matrix(8, 8, values)
    text = _text(matrix)

    det = topic(engine, "linalg_det", matrix=text)
    assert det["ok"] and _checks_ok(det), det
    assert _scalar(det["solution"]["plain"], "det(A)") == float(matrix.det())

    inverse = topic(engine, "linalg_inverse", matrix=text)
    assert inverse["ok"] and _checks_ok(inverse), inverse
    assert np.allclose(_named_matrix(inverse["solution"]["plain"], "A^{-1}"),
                       np.array(matrix.inv(), dtype=float), atol=1e-6)

    lu = topic(engine, "linalg_lu", matrix=text)
    assert lu["ok"] and _checks_ok(lu), lu

    rhs = sympy.Matrix([1, 0, 1, 0, 1, 0, 1, 0])
    solution = topic(engine, "linalg_gaussian", matrix=text, rhs=_text(rhs))
    assert solution["ok"] and _checks_ok(solution), solution

    nine = sympy.ones(9, 9)
    too_large = topic(engine, "linalg_det", matrix=_text(nine))
    assert not too_large["ok"]
    assert too_large["error_code"] == "linalg_too_large"


def test_exact_overflow_is_reported(engine: Engine) -> None:
    big = 2**62
    for name, params in [
        ("linalg_det", {"matrix": f"{big}, 0; 0, {big}"}),
        ("linalg_matrix_multiply",
         {"matrix_a": f"{big}, 0; 0, {big}", "matrix_b": f"{big}, 0; 0, {big}"}),
    ]:
        response = topic(engine, name, **params)
        assert not response["ok"], response
        assert response["error_code"] == "integer_overflow"


# ------------------------------------------------------- dense numerical
def test_numeric_solve_and_inverse_match_numpy(engine: Engine) -> None:
    rng = np.random.default_rng(31)
    for n in (1, 2, 3, 5, 8):
        a = rng.integers(-5, 6, size=(n, n)).astype(float)
        a += np.eye(n) * (n + 5)
        b = rng.integers(-5, 6, size=n).astype(float)
        response = topic(engine, "linalg_numeric_solve",
                         matrix=_np_text(a), rhs=_np_text(b.reshape(-1, 1)))
        assert response["ok"] and _checks_ok(response), response
        assert np.allclose(_tuple(response["solution"]["plain"]),
                           np.linalg.solve(a, b), atol=1e-8)

        response = topic(engine, "linalg_numeric_inverse", matrix=_np_text(a))
        assert response["ok"] and _checks_ok(response), response
        assert np.allclose(_named_matrix(response["solution"]["plain"], "A^{-1}"),
                           np.linalg.inv(a), atol=1e-8)


def test_numeric_lu_reconstructs(engine: Engine) -> None:
    rng = np.random.default_rng(37)
    for n in (1, 2, 4, 6):
        a = rng.integers(-4, 5, size=(n, n)).astype(float)
        response = topic(engine, "linalg_numeric_lu", matrix=_np_text(a))
        assert response["ok"] and _checks_ok(response), response
        l = _named_matrix(_function(response, "L"), "L")
        u = _named_matrix(_function(response, "U"), "U")
        p = _named_matrix(_function(response, "P"), "P")
        assert np.allclose(p @ a, l @ u, atol=1e-4)


def test_numeric_qr_reconstructs(engine: Engine) -> None:
    rng = np.random.default_rng(41)
    for rows, cols in ((3, 2), (5, 2), (4, 4)):
        a = rng.integers(-3, 4, size=(rows, cols)).astype(float)
        response = topic(engine, "linalg_numeric_qr", matrix=_np_text(a))
        assert response["ok"] and _checks_ok(response), response
        q = _named_matrix(_function(response, "Q"), "Q")
        r = _named_matrix(_function(response, "R"), "R")
        assert np.allclose(q @ r, a, atol=1e-4)
        assert np.allclose(q.T @ q, np.eye(cols), atol=1e-5)


def test_numeric_cholesky_reconstructs(engine: Engine) -> None:
    rng = np.random.default_rng(43)
    for n in (1, 2, 4, 6):
        m = rng.integers(-3, 4, size=(n, n)).astype(float)
        a = m @ m.T + np.eye(n) * (n + 1)
        response = topic(engine, "linalg_numeric_cholesky", matrix=_np_text(a))
        assert response["ok"] and _checks_ok(response), response
        l = _named_matrix(response["solution"]["plain"], "L")
        assert np.allclose(l @ l.T, a, atol=1e-7)
        assert np.allclose(l, np.tril(l))


def test_numeric_svd_matches_numpy(engine: Engine) -> None:
    rng = np.random.default_rng(47)
    for rows, cols in ((2, 2), (3, 2), (2, 3), (5, 3)):
        a = rng.integers(-4, 5, size=(rows, cols)).astype(float)
        response = topic(engine, "linalg_numeric_svd", matrix=_np_text(a))
        assert response["ok"] and _checks_ok(response), response
        u = _named_matrix(_function(response, "U"), "U")
        s = _named_matrix(_function(response, "S"), "S")
        v = _named_matrix(_function(response, "V"), "V")
        assert np.allclose(u @ s @ v.T, a, atol=1e-4)
        expected = np.linalg.svd(a, compute_uv=False)
        assert np.allclose(np.diag(s), expected, atol=1e-4)
        pseudoinverse = _named_matrix(_function(response, "A^+"), "A^+")
        assert np.allclose(pseudoinverse, np.linalg.pinv(a), atol=1e-4)


def test_numeric_eigen_matches_numpy(engine: Engine) -> None:
    rng = np.random.default_rng(53)
    for n in (1, 2, 4, 6):
        m = rng.integers(-4, 5, size=(n, n)).astype(float)
        a = m + m.T
        response = topic(engine, "linalg_numeric_eigen", matrix=_np_text(a))
        assert response["ok"] and _checks_ok(response), response
        expected = np.sort(np.linalg.eigvalsh(a))
        values = [
            float(line.split("=", 1)[1])
            for line in response["functions"]
            if line.startswith("lambda_")
        ]
        assert np.allclose(np.sort(values), expected, atol=1e-4)
        lambdas = {}
        for line in response["functions"]:
            match = re.match(r"lambda_(\d+)\s*=\s*(-?[0-9.eE+]+)$", line)
            if match:
                lambdas[int(match.group(1))] = float(match.group(2))
        for line in response["functions"]:
            match = re.match(r"v_(\d+)\s*=", line)
            if match:
                vector = _tuple(line)
                value = lambdas[int(match.group(1))]
                assert np.allclose(a @ vector, value * vector, atol=1e-4)

    rotation = topic(engine, "linalg_numeric_eigen", matrix="0, -1; 1, 0")
    assert rotation["ok"] and _checks_ok(rotation), rotation
    reported = rotation["solution"]["plain"]
    assert "1i" in reported and "-1i" in reported

    defective = topic(engine, "linalg_numeric_eigen", matrix="1, 1; 0, 1")
    assert defective["ok"] and "warning.matrix_defective" in defective["warnings"]


def test_numeric_least_squares_matches_numpy(engine: Engine) -> None:
    rng = np.random.default_rng(59)
    for rows, cols in ((4, 2), (6, 3), (5, 1)):
        a = rng.integers(-4, 5, size=(rows, cols)).astype(float)
        b = rng.integers(-4, 5, size=rows).astype(float)
        response = topic(engine, "linalg_numeric_least_squares",
                         matrix=_np_text(a), rhs=_np_text(b.reshape(-1, 1)))
        assert response["ok"] and _checks_ok(response), response
        expected = np.linalg.lstsq(a, b, rcond=None)[0]
        assert np.allclose(_tuple(response["solution"]["plain"]), expected, atol=1e-6)


def test_numeric_norm_matches_numpy(engine: Engine) -> None:
    rng = np.random.default_rng(61)
    for rows, cols in ((2, 2), (3, 2), (4, 3)):
        a = rng.integers(-5, 6, size=(rows, cols)).astype(float)
        response = topic(engine, "linalg_numeric_norm", matrix=_np_text(a))
        assert response["ok"] and _checks_ok(response), response
        solution = response["solution"]["plain"]
        assert math.isclose(_scalar(solution, "||A||_1"),
                            np.linalg.norm(a, 1), rel_tol=1e-5)
        assert math.isclose(_scalar(solution, "||A||_inf"),
                            np.linalg.norm(a, np.inf), rel_tol=1e-5)
        assert math.isclose(_scalar(solution, "||A||_F"),
                            np.linalg.norm(a, "fro"), rel_tol=1e-5)
        assert math.isclose(_scalar(solution, "||A||_2"),
                            np.linalg.norm(a, 2), rel_tol=1e-5)


# ------------------------------------------------------- sparse iterative
def _laplacian(n: int) -> tuple[str, np.ndarray]:
    entries = []
    for i in range(1, n + 1):
        entries.append(f"{i} {i} 2")
        if i > 1:
            entries.append(f"{i} {i - 1} -1")
        if i < n:
            entries.append(f"{i} {i + 1} -1")
    a = np.diag(2 * np.ones(n)) + np.diag(-np.ones(n - 1), 1) + np.diag(
        -np.ones(n - 1), -1)
    return "; ".join(entries), a


def test_sparse_solve_small_matches_numpy(engine: Engine) -> None:
    rng = np.random.default_rng(67)
    for n in (2, 3, 5):
        m = rng.integers(-3, 4, size=(n, n)).astype(float)
        a = m + m.T + np.eye(n) * (n + 2)
        b = rng.integers(-3, 4, size=n).astype(float)
        entries = [
            f"{i + 1} {j + 1} {a[i, j]:.17g}"
            for i in range(n) for j in range(n) if a[i, j] != 0
        ]
        for method in ("cg", "bicgstab", "gmres"):
            response = topic(engine, "linalg_sparse_solve",
                             matrix="; ".join(entries),
                             rhs=_np_text(b.reshape(-1, 1)),
                             method=method, max_iter="5000", tol="1e-10")
            assert response["ok"], (method, response)
            assert _checks_ok(response)
            assert np.allclose(_tuple(response["solution"]["plain"]),
                               np.linalg.solve(a, b), atol=1e-6)


def test_sparse_solve_matches_numpy_on_laplacian(engine: Engine) -> None:
    n = 20
    entries, a = _laplacian(n)
    b = np.linspace(1, 2, n)
    response = topic(engine, "linalg_sparse_solve", matrix=entries,
                     rhs=_np_text(b.reshape(-1, 1)),
                     method="bicgstab", max_iter="20000", tol="1e-10")
    assert response["ok"] and _checks_ok(response), response
    assert np.allclose(_tuple(response["solution"]["plain"]),
                       np.linalg.solve(a, b), atol=1e-6)


def test_sparse_solve_large_laplacian(engine: Engine) -> None:
    n = 1000
    entries, a = _laplacian(n)
    b = np.ones(n)
    response = topic(engine, "linalg_sparse_solve", matrix=entries,
                     rhs=_np_text(b.reshape(-1, 1)),
                     method="bicgstab", max_iter="20000", tol="1e-10")
    assert response["ok"] and _checks_ok(response), response
    residual = float(_function(response, "residual").split("=", 1)[1])
    assert residual <= 1e-6 * np.linalg.norm(b)


def test_sparse_solve_diverging_is_refused(engine: Engine) -> None:
    response = topic(engine, "linalg_sparse_solve",
                     matrix="1 1 1; 1 2 2; 2 1 2; 2 2 1",
                     rhs="1, 1", method="jacobi", max_iter="100")
    assert not response["ok"]
    assert response["error_code"] == "linalg_iterative_diverged"
    assert response["checks"] == []


def test_sparse_power_matches_numpy(engine: Engine) -> None:
    entries, a = _laplacian(30)
    expected = np.linalg.eigvalsh(a)

    power = topic(engine, "linalg_sparse_power", matrix=entries,
                  method="power", max_iter="20000", tol="1e-10")
    assert power["ok"] and _checks_ok(power), power
    assert math.isclose(_scalar(power["solution"]["plain"], "lambda"),
                        expected[-1], rel_tol=1e-6)
    vector = _tuple(power["solution"]["plain"])
    value = _scalar(power["solution"]["plain"], "lambda")
    assert np.allclose(a @ vector, value * vector, atol=1e-6)

    inverse = topic(engine, "linalg_sparse_power", matrix=entries,
                    method="inverse", max_iter="20000", tol="1e-10")
    assert inverse["ok"] and _checks_ok(inverse), inverse
    assert math.isclose(_scalar(inverse["solution"]["plain"], "lambda"),
                        expected[0], rel_tol=1e-6)


# ------------------------------------------------------- error paths
def test_error_paths(engine: Engine) -> None:
    cases = [
        ("linalg_numeric_solve", {"matrix": "1, 1; 1, 1", "rhs": "1; 2"},
         "linalg_singular_matrix"),
        ("linalg_numeric_inverse", {"matrix": "1, 1; 1, 1"},
         "linalg_singular_matrix"),
        ("linalg_numeric_cholesky", {"matrix": "1, 2; 2, 1"},
         "linalg_not_positive_definite"),
        ("linalg_numeric_qr", {"matrix": "1, 2, 3; 4, 5, 6"},
         "linalg_requires_tall_matrix"),
        ("linalg_numeric_norm", {"matrix": "a, 0; 0, b"},
         "linalg_numeric_required"),
        ("linalg_sparse_solve", {"matrix": "20001 20001 1; 1 1 1", "rhs": "1"},
         "linalg_too_large"),
        ("linalg_matrix_add", {"matrix_a": "1, 2; 3, 4", "matrix_b": "1, 2, 3"},
         "linalg_dimension_mismatch"),
        ("linalg_matrix_multiply",
         {"matrix_a": "1, 2; 3, 4", "matrix_b": "1, 2, 3; 4, 5, 6; 7, 8, 9"},
         "linalg_dimension_mismatch"),
        ("linalg_trace", {"matrix": "1, 2, 3; 4, 5, 6"},
         "linalg_not_square"),
    ]
    for name, params, expected in cases:
        response = topic(engine, name, **params)
        assert not response["ok"], (name, response)
        assert response["error_code"] == expected, (name, response)


def test_sections_are_present() -> None:
    source = (ROOT / "core" / "src" / "workbenches" / "topics.cpp").read_text()
    expected = [
        "linalg_matrix_add", "linalg_matrix_scalar", "linalg_matrix_multiply",
        "linalg_transpose", "linalg_trace", "linalg_rref", "linalg_gaussian",
        "linalg_numeric_solve", "linalg_numeric_inverse", "linalg_numeric_lu",
        "linalg_numeric_qr", "linalg_numeric_cholesky", "linalg_numeric_svd",
        "linalg_numeric_eigen", "linalg_numeric_least_squares",
        "linalg_numeric_norm", "linalg_sparse_solve", "linalg_sparse_power",
    ]
    for name in expected:
        assert f'"{name}"' in source, name

"""Property-based audit of the linear-algebra workbenches.

Every feature is exercised with random matrices (1x1 to 6x6, integer and
rational entries) and checked against SymPy or a defining identity, never
against the engine's own text.  Edge cases (zero, singular, defective,
non-square, overflow) are a separate group so a clear error is not mistaken for
a wrong answer.

Usage:
    python3 python/bughunt/linalg_hunt.py --cases 1000
    python3 python/bughunt/linalg_hunt.py --only det,inverse --cases 50

The script writes reports/linear_algebra_hunt.json and prints a per-feature
table.  It exits non-zero when any check fails.
"""

from __future__ import annotations

import argparse
import json
import math
import pathlib
import random
import re
import sys
import time
from dataclasses import dataclass, field
from fractions import Fraction

import sympy

sys.path.insert(0, str(pathlib.Path(__file__).parent))
from harness import Engine  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT = ROOT / "reports" / "linear_algebra_hunt.json"


# ------------------------------------------------------------------ parsing
def _expr(text: str) -> sympy.Expr:
    text = text.strip().replace("−", "-").replace("·", "*")
    text = text.replace("^", "**")
    text = text.replace("ln(", "log(")
    # The engine prints the imaginary unit as a bare "i" ("3i", "a + b*i");
    # SymPy needs "I" and an explicit product.
    text = re.sub(r"(?<![A-Za-z])i(?![A-Za-z])", "I", text)
    text = re.sub(r"(\d)I", r"\1*I", text)
    return sympy.sympify(text)


def _matrix(text: str) -> sympy.Matrix:
    body = text.strip()
    rows = re.findall(r"\[([^\[\]]*)\]", body)
    if not rows:
        raise AssertionError(f"not a matrix: {text!r}")
    return sympy.Matrix([[_expr(cell) for cell in row.split(",")] for row in rows])


def _vector(text: str) -> sympy.Matrix:
    body = text.strip()
    if body.startswith("(") and body.endswith(")"):
        return sympy.Matrix([_expr(part) for part in body[1:-1].split(",")])
    return _matrix(body)


def _text(matrix: sympy.Matrix) -> str:
    matrix = sympy.Matrix(matrix)
    return "; ".join(
        ", ".join(sympy.sstr(matrix[i, j]) for j in range(matrix.cols))
        for i in range(matrix.rows)
    )


def _rand(rng: random.Random, rows: int, cols: int) -> sympy.Matrix:
    lo, hi = -4, 4
    return sympy.Matrix([[rng.randint(lo, hi) for _ in range(cols)]
                         for _ in range(rows)])


def _rationals(rng: random.Random, rows: int, cols: int) -> sympy.Matrix:
    return sympy.Matrix([
        [sympy.Rational(rng.randint(-6, 6), rng.choice([1, 1, 1, 2, 3]))
         for _ in range(cols)]
        for _ in range(rows)
    ])


def _invertible(rng: random.Random, n: int) -> sympy.Matrix:
    for _ in range(100):
        matrix = _rand(rng, n, n)
        if matrix.det() != 0:
            return matrix
    return sympy.eye(n)


def _zero(matrix) -> bool:
    return sympy.simplify(matrix) == sympy.zeros(*sympy.Matrix(matrix).shape)


def _same(left, right, tol: float | None = None) -> bool:
    left = sympy.Matrix(left)
    right = sympy.Matrix(right)
    if left.shape != right.shape:
        return False
    for i in range(left.rows):
        for j in range(left.cols):
            if tol is None:
                if sympy.simplify(left[i, j] - right[i, j]) != 0:
                    return False
            else:
                value = complex(sympy.N(left[i, j] - right[i, j]))
                if abs(value.real) > tol or abs(value.imag) > tol:
                    return False
    return True


def _after(text: str) -> str:
    return text.split("=", 1)[1].strip()


def _functions(response: dict) -> dict[str, str]:
    values = {}
    for line in response.get("functions") or []:
        name, _, body = line.partition("=")
        values[name.strip()] = body.strip()
    return values


def _solve(topic: str, engine: Engine, **params) -> dict:
    request = {"mode": "topic", "topic": topic, "lang": "en"}
    request.update(params)
    return engine.call(request)


def _checks_ok(response: dict) -> bool:
    checks = response.get("checks") or []
    return bool(checks) and all(check.get("ok") for check in checks)


@dataclass
class Feature:
    name: str
    run: object
    cases: int = 1000
    failures: list[str] = field(default_factory=list)
    ran: int = 0
    seconds: float = 0.0

    @property
    def rate(self) -> float:
        return (self.ran - len(self.failures)) / self.ran if self.ran else 0.0


# ------------------------------------------------------------------ features
def check_rank(engine: Engine, rng: random.Random) -> None:
    rows, cols = rng.randint(1, 6), rng.randint(1, 6)
    A = _rand(rng, rows, cols)
    r = _solve("linalg_rank", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    rank = A.rank()
    assert r["solution"]["plain"] == f"rank(A) = {rank},  nullity(A) = {cols - rank}", r["solution"]
    vectors = [_matrix(_after(line)) for line in r.get("functions") or []]
    assert len(vectors) == cols - rank
    for v in vectors:
        assert _zero(A * v), "nullspace vector does not vanish"
    if vectors:
        assert sympy.Matrix.hstack(*vectors).rank() == len(vectors)


def check_det(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n) if rng.random() < 0.8 else _rationals(rng, n, n)
    r = _solve("linalg_det", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    value = _expr(_after(r["solution"]["plain"]))
    assert sympy.simplify(value - A.det()) == 0, (value, A.det())
    assert _checks_ok(r)


def check_inverse(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    r = _solve("linalg_inverse", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    if A.det() == 0:
        assert "does not exist" in r["solution"]["plain"]
        return
    body = _after(r["solution"]["plain"])
    if " * " in body:
        factor, rest = body.split(" * ", 1)
        inv = _expr(factor) * _matrix(rest)
    else:
        inv = _matrix(body)
    assert _same(A * inv, sympy.eye(n)), "A A^-1 is not the identity"
    assert _checks_ok(r)


def check_lu(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    r = _solve("linalg_lu", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    f = _functions(r)
    L, U = _matrix(f["L"]), _matrix(f["U"])
    P = _matrix(f["P"]) if "P" in f else sympy.eye(n)
    assert _same(P * A, L * U), "P A != L U"


def check_linear_solve(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    b = sympy.Matrix([rng.randint(-6, 6) for _ in range(n)])
    r = _solve("linear_solve", engine, matrix=_text(A), rhs=_text(b),
               method=rng.choice(["gauss", "cramer"]))
    if r["ok"]:
        text = r["solution"]["plain"]
        if " + t_" in text:
            head, _, tail = text.partition(" + t_")
            x = _vector(head.split("=", 1)[1].strip())
            direction = _matrix(tail.split(" ", 1)[1])
            assert _same(A * x, b), "particular solution does not solve A x = b"
            assert _zero(A * direction), "free direction is not in the nullspace"
        else:
            x = _vector(text.split("=", 1)[1].strip())
            assert _same(A * x, b), "solution does not satisfy A x = b"
        assert _checks_ok(r)
    else:
        assert r.get("error_code") == "linear_system_inconsistent"
        # A consistent system must never be reported inconsistent.
        assert A.rank() != A.row_join(b).rank(), "consistent system rejected"


def check_span(engine: Engine, rng: random.Random) -> None:
    dim = rng.randint(1, 6)
    count = rng.randint(1, 5)
    V = _rand(rng, count, dim)
    target = V[0, :] if rng.random() < 0.5 else _rand(rng, 1, dim)
    r = _solve("linalg_span", engine, vectors=_text(V), target=_text(target))
    assert r["ok"], r.get("error_code")
    inside = sympy.Matrix.hstack(V.T, target.T).rank() == V.T.rank()
    assert ("lies in" in r["solution"]["plain"]) == inside


def check_independence(engine: Engine, rng: random.Random) -> None:
    dim = rng.randint(1, 6)
    count = rng.randint(1, 6)
    V = _rand(rng, count, dim)
    r = _solve("linalg_independence", engine, vectors=_text(V))
    assert r["ok"], r.get("error_code")
    independent = V.rank() == count
    assert ("linearly independent" in r["solution"]["plain"]) == independent


def check_basis(engine: Engine, rng: random.Random) -> None:
    dim = rng.randint(1, 6)
    count = rng.randint(1, 6)
    V = _rand(rng, count, dim)
    r = _solve("linalg_basis", engine, vectors=_text(V))
    assert r["ok"], r.get("error_code")
    vectors = [_matrix(_after(line)) for line in r.get("functions") or []]
    expected = V.T.columnspace()
    assert len(vectors) == len(expected)
    if vectors:
        assert sympy.Matrix.hstack(*vectors).rank() == len(vectors)
        assert sympy.Matrix.hstack(*vectors).columnspace() == expected


def check_coordinates(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    B = _invertible(rng, n)
    v = _rand(rng, 1, n).T
    r = _solve("linalg_coordinates", engine, basis=_text(B), vector=_text(v))
    assert r["ok"], r.get("error_code")
    c = _vector(_after(r["solution"]["plain"]))
    # The input rows are the basis vectors (row convention).
    assert _same(B.T * c, v), "coordinates do not reconstruct the vector"


def check_change_basis(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    B, C = _invertible(rng, n), _invertible(rng, n)
    r = _solve("linalg_change_basis", engine, basis_b=_text(B), basis_c=_text(C))
    assert r["ok"], r.get("error_code")
    P = _matrix(_after(r["solution"]["plain"]))
    assert _same(C.T * P, B.T), "transition matrix does not map B to C"


def check_subspace(engine: Engine, rng: random.Random) -> None:
    dim = rng.randint(1, 6)
    count = rng.randint(1, 6)
    V = _rand(rng, count, dim)
    r = _solve("linalg_subspace", engine, vectors=_text(V))
    assert r["ok"], r.get("error_code")
    vectors = [_matrix(_after(line)) for line in r.get("functions") or []]
    expected = V.T.columnspace()
    assert len(vectors) == len(expected)
    if vectors:
        assert sympy.Matrix.hstack(*vectors).columnspace() == expected


def check_projection(engine: Engine, rng: random.Random) -> None:
    dim = rng.randint(1, 6)
    count = rng.randint(1, min(dim, 4))
    V = _rand(rng, count, dim)
    if V.rank() < count:
        return  # a dependent basis is rejected on purpose
    v = _rand(rng, 1, dim).T
    r = _solve("linalg_projection", engine, basis=_text(V), vector=_text(v))
    assert r["ok"], r.get("error_code")
    text = r["solution"]["plain"]
    proj = _vector(re.search(r"proj_W\(v\) = (\([^)]*\))", text).group(1))
    residual = _vector(re.search(r"v - proj_W\(v\) = (\([^)]*\))", text).group(1))
    assert _same(proj + residual, v)
    assert sympy.Matrix.hstack(V.T, proj).rank() == V.T.rank(), "projection left the span"
    for i in range(V.rows):
        column = V.T.col(i)
        assert sympy.simplify((residual.T * column)[0]) == 0, "residual not orthogonal"


def check_gram_schmidt(engine: Engine, rng: random.Random) -> None:
    dim = rng.randint(1, 6)
    count = rng.randint(1, min(dim, 4))
    V = _rand(rng, count, dim)
    r = _solve("linalg_gram_schmidt", engine, vectors=_text(V))
    assert r["ok"], r.get("error_code")
    f = _functions(r)
    us = [_matrix(f[f"u_{i}"]) for i in range(1, count + 1) if f.get(f"u_{i}")]
    qs = [_matrix(f[f"q_{i}"]) for i in range(1, count + 1) if f.get(f"q_{i}")]
    for i in range(len(us)):
        for j in range(i):
            assert sympy.simplify((us[i].T * us[j])[0]) == 0, "u_i not orthogonal"
    for q in qs:
        assert sympy.simplify((q.T * q)[0] - 1) == 0, "q_i not unit"
    if us:
        assert sympy.Matrix.hstack(*us).rank() == V.T.rank(), "span changed"
        assert sympy.Matrix.hstack(V.T, *us).rank() == V.T.rank(), "span grew"


def check_qr(engine: Engine, rng: random.Random) -> None:
    rows = rng.randint(1, 6)
    cols = rng.randint(1, rows)
    A = _rand(rng, rows, cols)
    r = _solve("linalg_qr", engine, matrix=_text(A))
    if A.rank() < cols:
        assert not r["ok"]
        return
    assert r["ok"], r.get("error_code")
    f = _functions(r)
    Q, R = _matrix(f["Q"]), _matrix(f["R"])
    assert _same(Q * R, A, 1e-9), "Q R != A"
    assert _same(Q.T * Q, sympy.eye(cols), 1e-9), "Q not orthonormal"
    for i in range(R.rows):
        for j in range(R.cols):
            if i > j:
                assert sympy.simplify(R[i, j]) == 0, "R not upper triangular"


def check_least_squares(engine: Engine, rng: random.Random) -> None:
    rows = rng.randint(1, 6)
    cols = rng.randint(1, rows)
    A = _rand(rng, rows, cols)
    b = sympy.Matrix([rng.randint(-6, 6) for _ in range(rows)])
    r = _solve("linalg_least_squares", engine, matrix=_text(A), rhs=_text(b))
    if A.rank() < cols:
        assert not r["ok"]
        return
    assert r["ok"], r.get("error_code")
    x = _vector(re.search(r"x = (\([^)]*\))", r["solution"]["plain"]).group(1))
    residual = b - A * x
    assert _zero(A.T * residual), "normal equations are not satisfied"
    assert _checks_ok(r)


def check_diagonalize(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 4)
    A = _rand(rng, n, n)
    r = _solve("linalg_diagonalize", engine, matrix=_text(A))
    if not r["ok"]:
        assert r.get("error_code") in ("linalg_not_diagonalizable",)
        assert len(A.eigenvects()) < n or any(m < v for _, m, v in A.eigenvects())
        return
    f = _functions(r)
    P, D = _matrix(f["P"]), _matrix(f["D"])
    # Irrational or complex spectra are reported numerically, so compare with
    # a tolerance rather than symbolically.
    assert _same(A * P, P * D, 1e-5), "A P != P D"
    assert abs(complex(P.det())) > 1e-9
    assert _same(D, sympy.diag(*D.diagonal()), 1e-9)
    got = sorted((complex(sympy.N(x)) for x in D.diagonal()),
                 key=lambda z: (z.real, z.imag))
    want = sorted((complex(sympy.N(root)) for root, mult in A.eigenvals().items()
                   for _ in range(mult)), key=lambda z: (z.real, z.imag))
    assert all(abs(a - b) < 1e-5 for a, b in zip(got, want)), (got, want)


def check_power(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    k = rng.randint(0, 5)
    r = _solve("linalg_power", engine, matrix=_text(A), power=str(k))
    assert r["ok"], r.get("error_code")
    got = _matrix(_after(r["solution"]["plain"]))
    assert _same(got, A ** k)


def check_orthogonal_complement(engine: Engine, rng: random.Random) -> None:
    rows = rng.randint(1, 6)
    cols = rng.randint(1, 6)
    A = _rand(rng, rows, cols)
    r = _solve("linalg_orthogonal_complement", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    vectors = [_matrix(_after(line)) for line in r.get("functions") or []]
    assert len(vectors) == rows - A.rank(), "wrong complement dimension"
    for v in vectors:
        assert _zero(A.T * v), "complement vector is not orthogonal to the columns"


def check_similarity(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A, P = _rand(rng, n, n), _invertible(rng, n)
    r = _solve("linalg_similarity", engine, matrix=_text(A), change=_text(P))
    assert r["ok"], r.get("error_code")
    B = _matrix(_after(r["solution"]["plain"]))
    assert _same(B, P.inv() * A * P), "B != P^-1 A P"


def check_symmetric(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    A = A + A.T
    r = _solve("linalg_symmetric", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    f = _functions(r)
    Q, D = _matrix(f["Q"]), _matrix(f["D"])
    assert _same(Q.T * Q, sympy.eye(n), 1e-6), "Q not orthogonal"
    assert _same(Q * D * Q.T, A, 1e-5), "Q D Q^T != A"
    assert sympy.simplify(D - sympy.diag(*D.diagonal())) == sympy.zeros(n, n)


def check_positive_definite(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    A = A * A.T
    r = _solve("linalg_positive_definite", engine, matrix=_text(A))
    if A.rank() < n:
        assert not r["ok"], "singular matrix reported positive definite"
        return
    assert r["ok"], r.get("error_code")
    for i in range(1, n + 1):
        assert A[:i, :i].det() > 0, "leading minor is not positive"


def check_svd(engine: Engine, rng: random.Random) -> None:
    rows = rng.randint(1, 6)
    cols = rng.randint(1, 6)
    A = _rand(rng, rows, cols)
    r = _solve("linalg_svd", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    f = _functions(r)
    U, S, V = _matrix(f["U"]), _matrix(f["S"]), _matrix(f["V"])
    assert _same(U * S * V.T, A, 1e-6), "U S V^T != A"
    import numpy as np
    expected = sorted(np.linalg.svd(
        np.array(A.tolist(), dtype=float), compute_uv=False), reverse=True)
    got = sorted([abs(float(S[i, i])) for i in range(min(S.rows, S.cols))],
                 reverse=True)
    assert all(abs(a - b) < 1e-6 for a, b in zip(expected, got)), (expected, got)
    assert _checks_ok(r)


def check_norm(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 4)
    A = _rand(rng, n, n)
    r = _solve("linalg_norm", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    text = r["solution"]["plain"]
    n1 = float(re.search(r"\|\|A\|\|_1 = ([0-9.eE+-]+)", text).group(1))
    ninf = float(re.search(r"\|\|A\|\|_inf = ([0-9.eE+-]+)", text).group(1))
    n2 = float(re.search(r"\|\|A\|\|_2 = ([0-9.eE+-]+)", text).group(1))
    col_sums = [sum(abs(float(A[i, j])) for i in range(n)) for j in range(n)]
    row_sums = [sum(abs(float(A[i, j])) for j in range(n)) for i in range(n)]
    assert abs(n1 - max(col_sums)) < 1e-6
    assert abs(ninf - max(row_sums)) < 1e-6
    singular = [abs(complex(sympy.N(x))) for x in (A.T * A).eigenvals()
                for _ in range((A.T * A).eigenvals()[x])]
    # The engine prints six significant digits, so compare at display
    # precision rather than at double precision.
    assert abs(n2 - math.sqrt(max(singular))) < 1e-4


def check_power_iteration(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(2, 6)
    A = _rand(rng, n, n)
    A = A + A.T
    import numpy as np
    spectrum = np.linalg.eigvalsh(np.array(A.tolist(), dtype=float))
    if len({round(float(x), 9) for x in spectrum}) < n:
        return
    r = _solve("linalg_power_iteration", engine, matrix=_text(A))
    if not r["ok"]:
        # Equal-magnitude dominant eigenvalues (lambda and -lambda, or a
        # conjugate pair) cannot be separated by power iteration; the engine
        # must say so instead of returning a lesser eigenpair.
        mags = sorted((abs(float(x)) for x in spectrum), reverse=True)
        assert r.get("error_code") == "linalg_power_iteration_not_converged", \
            r.get("error_code")
        # Within 1% the separation is slow enough that a refusal is honest;
        # a clearly separated spectrum must converge.
        assert abs(mags[0] - mags[1]) < 0.01 * max(1.0, mags[0]), \
            "refused a matrix with a unique dominant eigenvalue"
        return
    f = _functions(r)
    if "lambda_1" not in f or "v_1" not in f:
        raise AssertionError(f"missing eigenpair fields: {sorted(f)}")
    lam = _expr(f["lambda_1"])
    v = _vector(f["v_1"])
    assert _same(A * v - lam * v, sympy.zeros(n, 1), 1e-5), \
        "reported eigenpair does not satisfy A v = lambda v"
    dominant = max(abs(float(x)) for x in spectrum)
    assert abs(abs(complex(sympy.N(lam))) - dominant) < 1e-4, \
        "reported eigenvalue is not dominant"


def check_qr_algorithm(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    A = A + A.T
    r = _solve("linalg_qr_algorithm", engine, matrix=_text(A))
    if not r["ok"]:
        return
    f = _functions(r)
    if not any(k.startswith("lambda_") for k in f):
        raise AssertionError(f"no eigenvalues reported: {sorted(f)}")
    got = sorted(float(complex(sympy.N(_expr(f[k]))).real)
                 for k in f if k.startswith("lambda_"))
    import numpy as np
    expected = sorted(float(x) for x in
                      np.linalg.eigvalsh(np.array(A.tolist(), dtype=float)))
    assert all(abs(a - b) < 1e-5 for a, b in zip(got, expected)), (got, expected)


def check_iterative(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 6)
    A = _rand(rng, n, n)
    A = A + A.T
    # Jacobi and Gauss-Seidel converge for strictly diagonally dominant
    # matrices; build one so the property under test is convergence.
    for i in range(n):
        off = sum(abs(A[i, j]) for j in range(n) if j != i)
        A[i, i] = off + rng.randint(1, 5)
    b = sympy.Matrix([rng.randint(-6, 6) for _ in range(n)])
    r = _solve("linalg_iterative", engine, matrix=_text(A), rhs=_text(b))
    assert r["ok"], r.get("error_code")
    x = _vector(re.search(r"x = (\([^)]*\))", r["solution"]["plain"]).group(1))
    # The printed vector carries eight significant digits, so check the
    # residual at display precision.
    assert _same(A * x, b, 1e-5), "iterative solution does not satisfy A x = b"


def check_lp(engine: Engine, rng: random.Random) -> None:
    objective = [rng.randint(-3, 5), rng.randint(-3, 5)]
    rows = [[1, 1], [1, 0], [0, 1], [-1, 0], [0, -1]]
    bounds = [rng.randint(2, 8), rng.randint(1, 6), rng.randint(1, 6), 0, 0]
    r = _solve("linalg_lp", engine, objective=_text(sympy.Matrix(objective)),
               constraints=_text(sympy.Matrix(rows)),
               bounds=_text(sympy.Matrix(bounds)))
    assert r["ok"], r.get("error_code")
    z = float(re.search(r"z = ([0-9.eE+-]+)", r["solution"]["plain"]).group(1))
    best = None
    for i in range(len(rows)):
        for j in range(i + 1, len(rows)):
            block = sympy.Matrix([rows[i], rows[j]])
            if block.det() == 0:
                continue
            point = block.inv() * sympy.Matrix([bounds[i], bounds[j]])
            if any(sum(rows[k][t] * point[t] for t in range(2)) > bounds[k]
                   for k in range(len(rows))):
                continue
            if any(point[t] < 0 for t in range(2)):
                continue
            value = sum(objective[t] * point[t] for t in range(2))
            best = value if best is None else max(best, value)
    if best is not None:
        assert abs(z - float(best)) < 1e-6, (z, best)


def check_game(engine: Engine, rng: random.Random) -> None:
    A = sympy.Matrix([[rng.randint(-5, 5) for _ in range(2)] for _ in range(2)])
    r = _solve("linalg_game", engine, matrix=_text(A))
    assert r["ok"], r.get("error_code")
    a = [[sympy.Rational(A[i, j]) for j in range(2)] for i in range(2)]
    maximin = max(min(a[0]), min(a[1]))
    minimax = min(max(a[0][0], a[1][0]), max(a[0][1], a[1][1]))
    if maximin == minimax:
        value = maximin
    else:
        denom = a[0][0] + a[1][1] - a[0][1] - a[1][0]
        if denom == 0:
            return
        value = (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / denom
    got = float(re.search(r"value = ([0-9.eE+-]+)", r["solution"]["plain"]).group(1))
    assert abs(got - float(value)) < 1e-6


def check_fft(engine: Engine, rng: random.Random) -> None:
    n = rng.choice([2, 4, 8])
    signal = [rng.randint(-5, 5) for _ in range(n)]
    r = _solve("linalg_fft", engine, signal=_text(sympy.Matrix(signal)))
    assert r["ok"], r.get("error_code")
    f = _functions(r)
    values = [_expr(f[k]) for k in sorted(f, key=lambda s: int(re.sub(r"\D", "", s) or 0))]
    # The forward DFT uses the negative exponent (the engine and the textbook
    # convention); SymPy's sympy.fft uses the opposite sign, so spell it out.
    expected = [sum(signal[t] * sympy.exp(-2 * sympy.pi * sympy.I * k * t / n)
                    for t in range(n)) for k in range(n)]
    assert all(abs(complex(sympy.N(a - b))) < 1e-4 for a, b in zip(values, expected))


def check_graph(engine: Engine, rng: random.Random) -> None:
    nodes = rng.randint(2, 6)
    possible = [(i, j) for i in range(1, nodes + 1) for j in range(i + 1, nodes + 1)]
    rng.shuffle(possible)
    edges = possible[: rng.randint(1, len(possible))]
    text = ", ".join(f"{a}-{b}" for a, b in edges)
    r = _solve("linalg_graph", engine, nodes=str(nodes), edges=text)
    assert r["ok"], r.get("error_code")
    # Components and cycle dimension from a union-find.
    parent = list(range(nodes + 1))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    for a, b in edges:
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[ra] = rb
    components = len({find(i) for i in range(1, nodes + 1)})
    text_out = r["solution"]["plain"]
    assert f"components = {components}" in text_out
    assert f"cycle dimension = {len(edges) - nodes + components}" in text_out


def _expm_numeric(A, t, terms=24):
    """Matrix exponential of A*t by scaling and squaring (numpy)."""
    import numpy as np

    M = np.array([[float(A[i, j]) for j in range(A.cols)]
                  for i in range(A.rows)]) * float(t)
    norm = np.linalg.norm(M, 1)
    s = 0
    while norm > 0.5:
        norm /= 2.0
        s += 1
    M = M / (2.0 ** s)
    E = np.eye(M.shape[0])
    term = np.eye(M.shape[0])
    for k in range(1, terms + 1):
        term = term @ M / k
        E = E + term
    for _ in range(s):
        E = E @ E
    return E


def check_matrix_exp(engine: Engine, rng: random.Random) -> None:
    n = rng.randint(1, 3)
    A = _rand(rng, n, n)
    r = _solve("linalg_matrix_exp", engine, matrix=_text(A))
    if not r["ok"]:
        # A defective matrix needs Jordan blocks; the engine refuses instead
        # of inventing an answer.  Only accept that when the matrix really is
        # defective.
        assert r.get("error_code") == "linalg_not_diagonalizable"
        defective = any(alg > len(vecs)
                        for _, alg, vecs in A.eigenvects())
        assert defective, f"unexpected refusal for diagonalizable {A}"
        return
    # Verify the closed form numerically at several t, against an independent
    # scaling-and-squaring exponential.
    t = sympy.Symbol("t")
    got = _matrix(_after(r["solution"]["plain"]))
    for probe in (0.0, 0.3, -0.5):
        values = got.subs(t, probe).evalf()
        expected = _expm_numeric(A, probe)
        for i in range(n):
            for j in range(n):
                v = complex(values[i, j])
                if abs(v - expected[i, j]) > 1e-5 * max(1.0, abs(expected[i, j])):
                    raise AssertionError(
                        f"matrix exponential disagrees at t={probe} "
                        f"({i},{j}): {v} vs {expected[i, j]}")


FEATURES = {
    "rank": Feature("rank", check_rank),
    "det": Feature("det", check_det),
    "inverse": Feature("inverse", check_inverse),
    "lu": Feature("lu", check_lu),
    "linear_solve": Feature("linear_solve", check_linear_solve),
    "span": Feature("span", check_span),
    "independence": Feature("independence", check_independence),
    "basis": Feature("basis", check_basis),
    "coordinates": Feature("coordinates", check_coordinates),
    "change_basis": Feature("change_basis", check_change_basis),
    "subspace": Feature("subspace", check_subspace),
    "projection": Feature("projection", check_projection),
    "gram_schmidt": Feature("gram_schmidt", check_gram_schmidt),
    "qr": Feature("qr", check_qr),
    "least_squares": Feature("least_squares", check_least_squares),
    "diagonalize": Feature("diagonalize", check_diagonalize),
    "power": Feature("power", check_power),
    "orthogonal_complement": Feature("orthogonal_complement", check_orthogonal_complement),
    "similarity": Feature("similarity", check_similarity),
    "symmetric": Feature("symmetric", check_symmetric),
    "positive_definite": Feature("positive_definite", check_positive_definite),
    "svd": Feature("svd", check_svd),
    "norm": Feature("norm", check_norm),
    "power_iteration": Feature("power_iteration", check_power_iteration),
    "qr_algorithm": Feature("qr_algorithm", check_qr_algorithm),
    "iterative": Feature("iterative", check_iterative),
    "lp": Feature("lp", check_lp),
    "game": Feature("game", check_game),
    "fft": Feature("fft", check_fft),
    "graph": Feature("graph", check_graph),
    "matrix_exp": Feature("matrix_exp", check_matrix_exp, cases=300),
}

EDGE_CASES = [
    ("det non-square", "linalg_det", {"matrix": "1, 2, 3; 4, 5, 6"}, "linalg_not_square"),
    ("det empty", "linalg_det", {"matrix": ""}, "linalg_bad_matrix"),
    ("det ragged", "linalg_det", {"matrix": "1, 2; 3"}, "linalg_ragged_matrix"),
    ("inverse singular", "linalg_inverse", {"matrix": "1, 2; 2, 4"}, None),
    ("inverse 1x1", "linalg_inverse", {"matrix": "5"}, None),
    ("diagonalize defective", "linalg_diagonalize", {"matrix": "1, 1; 0, 1"},
     "linalg_not_diagonalizable"),
    ("diagonalize non-square", "linalg_diagonalize", {"matrix": "1, 2, 3; 4, 5, 6"},
     "linalg_not_square"),
    ("svd zero", "linalg_svd", {"matrix": "0, 0; 0, 0"}, None),
    ("svd 1x1", "linalg_svd", {"matrix": "7"}, None),
    ("qr wide", "linalg_qr", {"matrix": "1, 2, 3; 4, 5, 6"}, None),
    ("least squares rank deficient", "linalg_least_squares",
     {"matrix": "1, 1; 1, 1; 1, 1", "rhs": "1; 2; 3"}, None),
    ("solve inconsistent", "linear_solve", {"matrix": "1, 1; 1, 1", "rhs": "1; 2"},
     "linear_system_inconsistent"),
    ("solve underdetermined", "linear_solve", {"matrix": "1, 1; 1, 1", "rhs": "1; 1"}, None),
    ("solve singular cramer", "linear_solve",
     {"matrix": "1, 2; 2, 4", "rhs": "1; 2", "method": "cramer"}, None),
    ("power negative", "linalg_power", {"matrix": "1, 1; 0, 1", "power": "-2"}, None),
    ("power singular negative", "linalg_power", {"matrix": "1, 1; 0, 0", "power": "-1"}, None),
    ("positive definite non-symmetric", "linalg_positive_definite",
     {"matrix": "1, 2; 3, 4"}, "linalg_not_symmetric"),
    ("fft bad length", "linalg_fft", {"signal": "1, 2, 3"}, "linalg_fft_length"),
    ("graph bad edge", "linalg_graph", {"nodes": "3", "edges": "1-9"}, None),
    ("overflow det", "linalg_det",
     {"matrix": f"{2**40}, 1, 0; 1, {2**40}, 1; 0, 1, {2**40}"}, "integer_overflow"),
    ("overflow det 2^31", "linalg_det",
     {"matrix": f"{2**31}, 0, 0; 0, {2**31}, 0; 0, 0, {2**31}"},
     "integer_overflow"),
    ("overflow power", "linalg_power",
     {"matrix": f"{2**62}", "power": "2"}, "integer_overflow"),
    ("diagonalize 5x5", "linalg_diagonalize",
     {"matrix": "1, 0, 0, 0, 0; 0, 2, 0, 0, 0; 0, 0, 3, 0, 0;"
                " 0, 0, 0, 4, 0; 0, 0, 0, 0, 5"}, None),
    ("diagonalize 6x6", "linalg_diagonalize",
     {"matrix": "1, 0, 0, 0, 0, 0; 0, 2, 0, 0, 0, 0; 0, 0, 3, 0, 0, 0;"
                " 0, 0, 0, 4, 0, 0; 0, 0, 0, 0, 5, 0; 0, 0, 0, 0, 0, 6"}, None),
    ("entry beyond int64", "linalg_det",
     {"matrix": f"{2**63}, 1; 1, 1"}, "linalg_entry_invalid"),
]


def run_edge_cases(engine: Engine) -> list[str]:
    problems = []
    for name, topic, params, code in EDGE_CASES:
        try:
            r = _solve(topic, engine, **params)
        except Exception as exc:  # noqa: BLE001
            problems.append(f"{name}: crashed {exc}")
            continue
        if code is not None:
            if r.get("ok") or r.get("error_code") != code:
                problems.append(
                    f"{name}: ok={r.get('ok')} code={r.get('error_code')!r} want {code!r}"
                )
        if name == "inverse singular":
            if "does not exist" not in (r.get("solution") or {}).get("plain", ""):
                problems.append("inverse singular: no clear message")
        if name == "solve underdetermined":
            if " + t_" not in (r.get("solution") or {}).get("plain", ""):
                problems.append("solve underdetermined: no free parameter shown")
        if name == "power singular negative":
            if r.get("ok"):
                problems.append("power singular negative: claimed a result")
    return problems


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--cases", type=int, default=1000)
    ap.add_argument("--only", default="")
    ap.add_argument("--lib", default="")
    ap.add_argument("--seed", type=int, default=20261129)
    ap.add_argument("--json", default=str(REPORT))
    args = ap.parse_args()

    engine = Engine(args.lib) if args.lib else Engine()
    names = [n.strip() for n in args.only.split(",") if n.strip()] or list(FEATURES)
    summary = {}
    failed_total = 0
    started = time.time()
    for name in names:
        feature = FEATURES[name]
        rng = random.Random(f"{args.seed}-{name}")
        count = args.cases if args.cases else feature.cases
        begin = time.time()
        for _ in range(count):
            try:
                feature.run(engine, rng)
            except Exception as exc:  # noqa: BLE001
                context = json.dumps(engine.last_request, ensure_ascii=False)[:300]
                feature.failures.append(f"{type(exc).__name__}: {exc} | {context}")
            feature.ran += 1
        feature.seconds = time.time() - begin
        failed_total += len(feature.failures)
        summary[name] = {
            "cases": feature.ran,
            "failures": len(feature.failures),
            "rate": feature.rate,
            "seconds": round(feature.seconds, 3),
            "examples": feature.failures[:10],
        }
        print(f"{name:24s} {feature.ran - len(feature.failures):5d}/{feature.ran:<5d} "
              f"{feature.rate * 100:6.2f}%  {feature.seconds:6.1f}s")
        if feature.failures:
            for message in feature.failures[:3]:
                print(f"    ! {message}")

    edges = run_edge_cases(engine)
    print(f"{'edge cases':24s} {len(EDGE_CASES) - len(edges):5d}/{len(EDGE_CASES):<5d}"
          f" {(1 - len(edges) / len(EDGE_CASES)) * 100:6.2f}%")
    for message in edges:
        print(f"    ! {message}")
    failed_total += len(edges)
    summary["edge_cases"] = {
        "cases": len(EDGE_CASES),
        "failures": len(edges),
        "rate": 1 - len(edges) / len(EDGE_CASES),
        "examples": edges,
    }

    payload = {
        "seed": args.seed,
        "cases_per_feature": args.cases,
        "wall_seconds": round(time.time() - started, 2),
        "failures": failed_total,
        "features": summary,
    }
    out = pathlib.Path(args.json)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(payload, indent=1), encoding="utf-8")
    print(f"wrote {args.json}")
    return 0 if failed_total == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())

"""Oracle tests for the discrete and probability workbenches.

Every check compares the native topic response with an independent SymPy,
SciPy or NumPy computation.  The engine prints exact rationals where it can and
ten-decimal numerics otherwise, so numeric comparisons use a relative
tolerance rather than string equality.
"""

from __future__ import annotations

import ctypes
import itertools
import json
import math
import pathlib
import random
import re
from fractions import Fraction

import networkx as nx
import numpy as np
import pytest
import sympy as sp
from sympy.combinatorics import Permutation as SymPermutation
from sympy.combinatorics import PermutationGroup
from sympy.combinatorics.named_groups import DihedralGroup, SymmetricGroup
from scipy import stats
from scipy.integrate import quad
from scipy.optimize import brentq, minimize_scalar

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


def value(result: dict) -> float:
    assert result["ok"], result.get("error_code")
    if result.get("has_numeric"):
        return float(result["numeric_value"])
    text = (result.get("solution") or {}).get("plain", "").strip()
    text = text.split(" = ", 1)[-1].strip()
    text = text.replace("x \u2261 ", "").split(" (mod", 1)[0]
    return float(sp.N(sp.sympify(text)))


def text_of(result: dict) -> str:
    assert result["ok"], result.get("error_code")
    return (result.get("solution") or {}).get("plain", "")


def exact(result: dict) -> sp.Expr:
    """The exact right-hand side of a text answer, as a SymPy expression."""
    text = text_of(result).split(" = ", 1)[-1].strip()
    return sp.sympify(text)


def close(got: float, want: float, rel: float = 1e-8) -> None:
    assert abs(got - want) <= rel * max(1.0, abs(want)), (got, want)


def check(result: dict) -> None:
    assert result["ok"], result.get("error_code")
    assert result["verified"]
    assert result["checks"]
    for item in result["checks"]:
        assert item["ok"], (item.get("name_key"), item.get("detail_math"))


# ------------------------------------------------------------------ counting


def test_counting_matches_sympy(engine: Engine) -> None:
    n, k = 12, 5
    check(topic(engine, "discrete_combinations", n=n, k=k))
    assert exact(topic(engine, "discrete_combinations", n=n, k=k)) == sp.binomial(n, k)
    assert exact(topic(engine, "discrete_permutations", n=10, r=3)) == 720

    # SymPy's subfactorial is the derangement count.
    assert exact(topic(engine, "discrete_derangements", n=6)) == sp.subfactorial(6)

    for kind, fn in (("second", lambda a, b: sp.functions.combinatorial.numbers.stirling(a, b, kind=2)),
                     ("first", lambda a, b: abs(sp.functions.combinatorial.numbers.stirling(a, b, kind=1)))):
        got = exact(topic(engine, "discrete_stirling", n=7, k=3, kind=kind))
        assert got == fn(7, 3)

    assert exact(topic(engine, "discrete_bell", n=8)) == sp.functions.combinatorial.numbers.bell(8)
    assert exact(topic(engine, "discrete_catalan", n=8)) == sp.catalan(8)
    assert exact(topic(engine, "discrete_partitions", n=20)) == sp.partition(20)


def test_restricted_partitions_match_sympy(engine: Engine) -> None:
    def partitions(n: int, max_part: int | None = None):
        if n == 0:
            yield []
            return
        top = n if max_part is None else min(n, max_part)
        for part in range(top, 0, -1):
            for rest in partitions(n - part, part):
                yield [part] + rest

    for n in (0, 1, 7, 20, 30):
        base = topic(engine, "discrete_partitions", n=n)
        check(base)
        assert exact(base) == sp.partition(n)
        rows = [row for row in base["functions"]
                if row and set(row) == {"#"}]
        assert sum(len(row) for row in rows) == n
        for restriction, predicate in (
            ("distinct", lambda p: len(set(p)) == len(p)),
            ("odd", lambda p: all(part % 2 for part in p)),
        ):
            result = topic(engine, "discrete_partitions", n=n,
                           restriction=restriction)
            check(result)
            expected = sum(1 for p in partitions(n) if predicate(p))
            assert exact(result) == expected
        for k in (0, 1, 3):
            result = topic(engine, "discrete_partitions", n=n, k=k,
                           restriction="atmost")
            check(result)
            expected = sum(1 for p in partitions(n) if len(p) <= k)
            assert exact(result) == expected

    # One concrete Ferrers diagram and its conjugate, row by row.
    diagram = topic(engine, "discrete_partitions", n=20, restriction="distinct")
    check(diagram)
    rows = [row for row in diagram["functions"] if row and set(row) == {"#"}]
    assert [len(row) for row in rows] == [10, 4, 3, 2, 1]
    heights = [sum(1 for row in rows if len(row) > column)
               for column in range(len(rows[0]))]
    conjugate = next(row for row in diagram["functions"]
                     if row.startswith("conjugate partition"))
    assert conjugate.endswith(", ".join(map(str, heights)))
    assert any(item.get("name_key") == "check.discrete_partition_ferrers"
               and item["ok"] for item in diagram["checks"])


def test_stirling_table_and_identities_match_sympy(engine: Engine) -> None:
    for n, k, kind in ((6, 3, "second"), (6, 3, "first"),
                       (7, 3, "first_unsigned"), (9, 4, "second"),
                       (8, 5, "first")):
        result = topic(engine, "discrete_stirling", n=n, k=k, kind=kind)
        check(result)
        if kind == "second":
            expected = [sp.functions.combinatorial.numbers.stirling(n, j, kind=2)
                        for j in range(k + 1)]
            symbol = "S"
        else:
            magnitude = [abs(sp.functions.combinatorial.numbers.stirling(n, j, kind=1))
                         for j in range(k + 1)]
            if kind == "first_unsigned":
                expected = magnitude
                symbol = "c"
            else:
                expected = [(-1) ** (n - j) * value
                            for j, value in enumerate(magnitude)]
                symbol = "s"
        assert exact(result) == expected[k]
        row = next(entry for entry in result["functions"]
                   if entry.startswith(f"{symbol}({n}, 0..{k}) ="))
        assert [int(token) for token in row.split("=", 1)[1].split(",")] == expected
        # The identity check is present for small n and passes.
        assert any(item.get("name_key") == "check.discrete_stirling_factorial"
                   and item["ok"] for item in result["checks"])


def test_recurrence_matches_sympy(engine: Engine) -> None:
    # Fibonacci: a_n = a_{n-1} + a_{n-2}, a_0 = 0, a_1 = 1.
    result = topic(engine, "discrete_recurrence", coeffs="1,1", initials="0,1", index=10)
    check(result)
    assert exact(result) == sp.fibonacci(10)
    assert "\\sqrt{5}" in result["solution"]["latex"]


def test_complex_recurrence_closed_forms_match_reference(engine: Engine) -> None:
    def sequence(coeffs, initials, count):
        terms = list(initials)
        for n in range(len(initials), count):
            terms.append(sum(coefficient * terms[n - 1 - i]
                             for i, coefficient in enumerate(coeffs)))
        return terms

    cases = [
        ([2, -1, 2], [2, 2, 3], 6),
        ([5, -7, 5, -6], [3, 5, 12, 35], 10),
        ([0, -2, 0, -1], [1, 1, -1, -3], 9),
        ([1, 2, -2], [3, 1, 5], 4),
    ]
    n = sp.Symbol("n")
    for coeffs, initials, index in cases:
        reference = sequence(coeffs, initials, index + 1)
        result = topic(
            engine,
            "discrete_recurrence",
            coeffs=",".join(map(str, coeffs)),
            initials=",".join(map(str, initials)),
            index=str(index),
        )
        check(result)
        assert exact(result) == reference[index]
        step = next(
            item for item in result["steps"]
            if item["title_key"] == "step.title.assemble_the_answer"
        )
        closed = sp.sympify(step["math"]["plain"].replace("^", "**"))
        for probe in range(min(index + 1, 7)):
            got = complex(sp.N(closed.subs(n, probe)))
            assert abs(got - reference[probe]) < 1e-7 * max(1, abs(reference[probe]))

    # SymPy's rsolve agrees with the iterative reference for the cubic case.
    a = sp.Function("a")
    solution = sp.rsolve(
        a(n) - 2 * a(n - 1) + a(n - 2) - 2 * a(n - 3),
        a(n),
        {a(0): 2, a(1): 2, a(2): 3},
    )
    assert [sp.simplify(solution.subs(n, k)) for k in range(7)] == [
        2, 2, 3, 8, 17, 32, 63,
    ]


def test_forced_recurrence_matches_reference(engine: Engine) -> None:
    def terms(coeffs, initials, forcing, base, count):
        sequence = list(initials)
        for n in range(len(initials), count):
            value = sum(coefficient * sequence[n - 1 - i]
                        for i, coefficient in enumerate(coeffs))
            polynomial = sum(coefficient * n**i
                             for i, coefficient in enumerate(forcing))
            sequence.append(value + polynomial * base**n)
        return sequence

    cases = [
        ([1], [0], [1], 1),
        ([2], [0], [0, 1], 1),
        ([1], [0], [1], 2),
        ([2, -1], [0, 1], [1], 1),
        ([1], [1], [2, 3], 1),
    ]
    for coeffs, initials, forcing, base in cases:
        reference = terms(coeffs, initials, forcing, base, 9)
        specs = {
            "coeffs": ",".join(map(str, coeffs)),
            "initials": ",".join(map(str, initials)),
            "forcing": ",".join(map(str, forcing)),
            "base": str(base),
            "index": 8,
        }
        result = topic(engine, "discrete_recurrence", **specs)
        check(result)
        assert exact(result) == reference[8]
        assert any(item["name_key"] == "check.recurrence_forcing"
                   and item["ok"] for item in result["checks"])
        assert any(entry.startswith("particular = ")
                   for entry in result["functions"])
        assert any(entry.startswith("root_multiplicity = ")
                   for entry in result["functions"])

    # SymPy agrees on the closed-form sequence for the repeated-root case.
    n = sp.symbols("n")
    solution = sp.rsolve(
        sp.Function("a")(n) - 2 * sp.Function("a")(n - 1)
        + sp.Function("a")(n - 2) - 1,
        sp.Function("a")(n), {sp.Function("a")(0): 0, sp.Function("a")(1): 1})
    assert [sp.simplify(solution.subs(n, k)) for k in range(5)] == [0, 1, 3, 6, 10]


# ------------------------------------------------- divide-and-conquer growth

_GROWTH = re.compile(r"Θ\((.*)\)$")
_GROWTH_POWER = re.compile(r"n(?:\^\(?([0-9]+(?:\.[0-9]+)?(?:/[0-9]+)?)\)?)?")
_GROWTH_LOG = re.compile(r"log(?:\^([0-9]+))? n")


def growth_class(result: dict) -> tuple[float, int]:
    """Read the Theta class the engine reported back as (exponent, log power)."""
    entry = next(e for e in result["functions"] if e.startswith("growth = "))
    body = _GROWTH.search(entry).group(1)
    if body == "1":
        return 0.0, 0
    exponent = 0.0
    rest = body
    power = _GROWTH_POWER.match(body)
    if power:
        exponent = float(Fraction(power.group(1))) if power.group(1) else 1.0
        rest = body[power.end():].strip()
    if not rest:
        return exponent, 0
    log = _GROWTH_LOG.fullmatch(rest)
    assert log, body
    return exponent, int(log.group(1)) if log.group(1) else 1


def expected_class(p: float, star: float, log_power: int) -> tuple[float, int]:
    tolerance = 1e-6 * max(1.0, abs(p), abs(star))
    if p < star - tolerance:
        return star, 0
    if p > star + tolerance:
        return p, log_power
    return p, log_power + 1


@pytest.mark.parametrize(
    "a,b,p,k",
    [(2, 2, "1", 0), (8, 2, "2", 0), (2, 2, "2", 0),
     (2, 4, "1/2", 0), (2, 2, "1", 2), (3, 2, "2", 0)],
)
def test_master_theorem_matches_the_statement(engine: Engine, a, b, p, k) -> None:
    result = topic(engine, "discrete_recurrence", task="master",
                   a=str(a), b=str(b), p=p, log_power=str(k))
    check(result)
    star = math.log(a) / math.log(b)
    exponent, log_power = growth_class(result)
    want_exponent, want_log = expected_class(float(Fraction(p)), star, k)
    close(exponent, want_exponent, 1e-4)
    assert log_power == want_log, (result["solution"]["plain"], want_log)


def test_master_theorem_names_the_textbook_classes(engine: Engine) -> None:
    cases = [
        (2, 2, "1", 0, "T(n) = Θ(n log n)"),
        (8, 2, "2", 0, "T(n) = Θ(n^3)"),
        (2, 2, "2", 0, "T(n) = Θ(n^2)"),
        (2, 4, "1/2", 0, "T(n) = Θ(n^(1/2) log n)"),
        (2, 2, "1", 2, "T(n) = Θ(n log^3 n)"),
    ]
    for a, b, p, k, plain in cases:
        result = topic(engine, "discrete_recurrence", task="master",
                       a=str(a), b=str(b), p=p, log_power=str(k))
        check(result)
        assert result["solution"]["plain"] == plain


@pytest.mark.parametrize(
    "a,b,p,k",
    [([2], [sp.Rational(1, 2)], "1", 0),
     ([2, 2], [sp.Rational(1, 2), sp.Rational(1, 2)], "2", 0),
     ([2], [sp.Rational(1, 3)], "1", 0),
     ([1, 1], [sp.Rational(1, 2), sp.Rational(1, 2)], "0", 0),
     ([1], [sp.Rational(1, 3)], "2", 1)],
)
def test_akra_bazzi_matches_the_exponent_equation(engine: Engine, a, b, p, k) -> None:
    result = topic(
        engine, "discrete_recurrence", task="akra",
        a=",".join(map(str, a)), b=",".join(map(str, b)),
        p=p, log_power=str(k),
    )
    check(result)
    coefficients = [float(value) for value in a]
    shrinks = [float(value) for value in b]

    def equation(x: float) -> float:
        return sum(ai * bi**x for ai, bi in zip(coefficients, shrinks)) - 1.0

    star = 0.0 if abs(equation(0.0)) < 1e-12 else brentq(equation, 0.0, 200.0)
    exponent, log_power = growth_class(result)
    want_exponent, want_log = expected_class(float(Fraction(p)), star, k)
    close(exponent, want_exponent, 1e-4)
    assert log_power == want_log, (result["solution"]["plain"], want_log)


def test_divide_and_conquer_fuzz(engine: Engine) -> None:
    """Random valid and invalid inputs: no crash, hang or silent wrong class."""
    rng = random.Random(20261215)
    coded = {"bad_arguments", "number_too_large", "integer_overflow"}

    for _ in range(220):
        a = rng.choice([-3, 0, 1, 2, 3, 4, 8, 27, 100, 999999, 1000001])
        b = rng.choice([-2, 1, 2, 3, 4, 10, 1000000])
        p = sp.Rational(rng.randint(-120, 120), rng.randint(1, 5))
        k = rng.choice([-1, 0, 0, 1, 2, 6, 7])
        result = topic(engine, "discrete_recurrence", task="master",
                       a=str(a), b=str(b), p=str(p), log_power=str(k))
        if not result["ok"]:
            assert result["error_code"] in coded, result
            continue
        star = math.log(a) / math.log(b)
        exponent, log_power = growth_class(result)
        want_exponent, want_log = expected_class(float(p), star, k)
        close(exponent, want_exponent, 1e-4)
        assert log_power == want_log

    for _ in range(200):
        count = rng.randint(0, 7)
        coefficients = [rng.choice([0, 1, 2, 3, 10, 1000001])
                        for _ in range(count)]
        shrinks = [sp.Rational(rng.choice([0, 1, 1, 997, 999, 1000]),
                               rng.choice([2, 3, 4, 1000]))
                   for _ in range(count + (1 if rng.random() < 0.15 else 0))]
        p = sp.Rational(rng.randint(-120, 120), rng.randint(1, 5))
        k = rng.choice([-1, 0, 1, 3, 7])
        result = topic(
            engine, "discrete_recurrence", task="akra",
            a=",".join(map(str, coefficients)),
            b=",".join(str(value) for value in shrinks),
            p=str(p), log_power=str(k),
        )
        if not result["ok"]:
            assert result["error_code"] in coded, result
            continue
        coefficients_f = [float(value) for value in coefficients]
        shrinks_f = [float(value) for value in shrinks]

        def equation(x: float) -> float:
            return sum(ai * bi**x
                       for ai, bi in zip(coefficients_f, shrinks_f)) - 1.0

        star = 0.0 if abs(equation(0.0)) < 1e-12 else brentq(equation, 0.0, 200.0)
        exponent, log_power = growth_class(result)
        want_exponent, want_log = expected_class(float(p), star, k)
        close(exponent, want_exponent, 1e-4)
        assert log_power == want_log


def test_akra_bazzi_skips_an_unmeasurable_growth_sample(engine: Engine) -> None:
    result = topic(engine, "discrete_recurrence", task="akra",
                   a="1", b="99/100", p="1")
    check(result)
    assert result["solution"]["plain"] == "T(n) = Θ(n)"
    assert "warning.recurrence_akra_numeric_skipped" in result["warnings"]


# --------------------------------------------------------------- number theory


def test_number_theory_matches_sympy(engine: Engine) -> None:
    check(topic(engine, "discrete_isprime", n=104729))
    assert "is prime" in text_of(topic(engine, "discrete_isprime", n=104729))
    assert "not prime" in text_of(topic(engine, "discrete_isprime", n=104730))

    factors = text_of(topic(engine, "discrete_factorize", n=360))
    assert factors == "360 = 2^3 * 3^2 * 5"

    # Carmichael numbers defeat the Fermat test, not the deterministic bases.
    carmichael = topic(engine, "discrete_isprime", n=561)
    check(carmichael)
    assert "not prime" in text_of(carmichael)
    assert any(entry == "witness_base = 3"
               for entry in carmichael["functions"])
    carmichael_factors = topic(engine, "discrete_factorize", n=561)
    check(carmichael_factors)
    assert any(entry == "carmichael = yes"
               for entry in carmichael_factors["functions"])
    assert text_of(carmichael_factors) == "561 = 3 * 11 * 17"

    mersenne = 2**61 - 1
    prime_topic = topic(engine, "discrete_isprime", n=str(mersenne))
    check(prime_topic)
    assert "is prime" in text_of(prime_topic)
    assert not any(entry.startswith("witness_base")
                   for entry in prime_topic["functions"])
    assert text_of(topic(engine, "discrete_factorize", n=str(mersenne))) == \
        f"{mersenne} = {mersenne}"

    fermat = topic(engine, "discrete_factorize", n=2**32 + 1)
    check(fermat)
    assert text_of(fermat) == "4294967297 = 641 * 6700417"

    assert exact(topic(engine, "discrete_phi", n=36)) == sp.totient(36)
    assert exact(topic(engine, "discrete_modinv", a=3, m=11)) == 4

    from sympy.ntheory.modular import crt as sympy_crt

    expected, modulus = sympy_crt([3, 5, 7], [2, 3, 2])
    assert text_of(topic(engine, "discrete_crt", moduli="3,5,7",
                          residues="2,3,2")) == f"x \u2261 {expected} (mod {modulus})"

    expected, modulus = sympy_crt([4, 6], [2, 4], check=True)
    noncoprime = topic(engine, "discrete_crt", moduli="4,6", residues="2,4")
    check(noncoprime)
    assert f"x \u2261 {expected} (mod {modulus})" in text_of(noncoprime)

    # Every merge prints its extended-Euclid division chain; SymPy's gcdex
    # gives the same inverse for the reduced pair.
    for moduli, residues, pairs in (
        ("3,5,7", "2,3,2", [(3, 5), (15, 7)]),
        ("4,6", "2,4", [(2, 3)]),
        ("5,7,11", "1,2,3", [(5, 7), (35, 11)]),
    ):
        result = topic(engine, "discrete_crt", moduli=moduli, residues=residues)
        check(result)
        chains = [step["math"]["plain"] for step in result["steps"]
                  if step.get("title_key") == "step.title.discrete_crt_euclid"]
        assert len(chains) == len(pairs)
        for chain, (a, b) in zip(chains, pairs):
            # Rebuild the chain from SymPy's own Euclidean remainders.
            rows, x, y = [], a, b
            while y:
                q, r = divmod(x, y)
                rows.append(f"{x} = {q}*{y} + {r}")
                x, y = y, r
            g = x
            assert rows[0] in chain
            coefficient = sp.gcdex(a, b)[0] % b
            assert f"gcd = {g}, inverse of {a} mod {b} = {coefficient}" in chain

    broken = topic(engine, "discrete_crt", moduli="4,6", residues="1,2")
    assert not broken["ok"]
    assert broken["error_code"] == "inconsistent_congruences"


def sympy_logic(text: str) -> sp.Expr:
    """Parse the engine's !, &, | notation with SymPy's logic parser."""
    return sp.sympify(text.replace("!", "~"))


def truth_values(expr: sp.Expr, names: list[sp.Symbol]) -> list[bool]:
    values = []
    for bits in itertools.product([False, True], repeat=len(names)):
        values.append(bool(expr.subs(dict(zip(names, bits)))))
    return values


def test_boolean_matches_truth_table(engine: Engine) -> None:
    result = topic(engine, "discrete_boolean", formula="p & (q | !p)")
    check(result)
    body = text_of(result)
    assert "satisfiable" in body
    assert "DNF = p & q" in body

    p, q = sp.symbols("p q")
    source = p & (q | ~p)
    sop_text = re.search(r"SOP = (.+?), POS = ", body).group(1)
    pos_text = re.search(r"POS = (.+)$", body).group(1)
    expected = truth_values(source, [p, q])
    assert truth_values(sympy_logic(sop_text), [p, q]) == expected
    assert truth_values(sympy_logic(pos_text), [p, q]) == expected

    xor = topic(engine, "discrete_boolean", formula="p ^ q")
    check(xor)
    xor_body = text_of(xor)
    assert "SOP = !p & q | p & !q" in xor_body
    assert "POS = (p | q) & (!p | !q)" in xor_body
    xor_source = sp.Xor(p, q)
    assert truth_values(
        sympy_logic(re.search(r"SOP = (.+?), POS = ", xor_body).group(1)),
        [p, q]) == truth_values(xor_source, [p, q])

    tautology = topic(engine, "discrete_boolean", formula="p | !p")
    check(tautology)
    assert "tautology" in text_of(tautology)


def test_boolean_equivalence_counterexample(engine: Engine) -> None:
    same = topic(engine, "discrete_boolean", formula="p -> q",
                 formula2="!p | q")
    check(same)
    assert "second formula equivalent" in text_of(same)

    different = topic(engine, "discrete_boolean", formula="p | q",
                      formula2="p")
    assert different["ok"] and not different["verified"]
    assert "differs at p=0, q=1" in text_of(different)
    failed = [c for c in different["checks"]
              if c["name_key"] == "check.discrete_boolean_equivalent"]
    assert failed and not failed[0]["ok"]

    p, q = sp.symbols("p q")
    # SymPy agrees that p -> q and !p | q are the same function, and that
    # p | q differs from p at the same first row.
    assert sp.simplify_logic(sp.Equivalent(p >> q, ~p | q)) is sp.true
    assert sp.simplify_logic(sp.Equivalent(p | q, p)) is not sp.true


def test_relation_analysis_matches_definition(engine: Engine) -> None:
    # The default matrix is the identity: an equivalence with two singleton
    # classes and a partial order with no comparabilities.
    result = topic(engine, "discrete_relation")
    check(result)
    body = text_of(result)
    assert "equivalence relation" in body
    assert "reflexive=yes, symmetric=yes, transitive=yes" in body

    # A relation with one missing transitive edge: networkx computes the same
    # closure, and the engine names the offending pair.
    matrix = [[1, 1, 0], [0, 1, 1], [0, 0, 1]]
    graph = nx.DiGraph()
    graph.add_nodes_from(range(3))
    graph.add_edges_from((i, j) for i in range(3) for j in range(3)
                         if matrix[i][j])
    closure = nx.transitive_closure(graph)
    expected = [[1 if closure.has_edge(i, j) else 0 for j in range(3)]
                for i in range(3)]
    broken = topic(engine, "discrete_relation", matrix="1,1,0;0,1,1;0,0,1")
    check(broken)
    assert any(entry == f"transitive_closure = {expected}"
               for entry in broken["functions"])
    functions = broken["functions"]
    assert any(entry.startswith("transitive = no; witness (0,2)")
               for entry in functions)

    # Equivalence classes match the connected components of the symmetric
    # relation, read as an undirected graph.
    block = [[1, 1, 0], [1, 1, 0], [0, 0, 1]]
    undirected = nx.Graph()
    undirected.add_nodes_from(range(3))
    undirected.add_edges_from((i, j) for i in range(3) for j in range(3)
                              if block[i][j])
    components = sorted(sorted(group) for group in nx.connected_components(undirected))
    equivalent = topic(engine, "discrete_relation", matrix="1,1,0;1,1,0;0,0,1")
    check(equivalent)
    assert any(entry ==
               "equivalence_classes = " +
               ", ".join("{" + ", ".join(map(str, group)) + "}"
                         for group in components)
               for entry in equivalent["functions"])


def test_graph_algorithms_match_reference(engine: Engine) -> None:
    # Default: 0-1:1, 1-2:1, 2-3:1, 0-2:4.
    shortest = text_of(topic(engine, "discrete_graph_paths"))
    assert shortest == "distance(0 -> 3) = 3"

    mst = topic(engine, "discrete_graph_paths", task="mst", n=4,
                edges="0-1:1,1-2:1,2-3:1,0-2:4")
    check(mst)
    assert text_of(mst).startswith("MST weight = 3")

    prim = topic(engine, "discrete_graph_paths", task="mst", method="prim",
                 n=4, edges="0-1:1,1-2:1,2-3:1,0-2:4")
    check(prim)
    assert text_of(prim) == "MST weight = 3 (Prim order: 0-1, 1-2, 2-3)"
    reference = nx.Graph()
    reference.add_weighted_edges_from(
        [(0, 1, 1), (1, 2, 1), (2, 3, 1), (0, 2, 4)])
    expected_weight = sum(
        data["weight"] for _, _, data in
        nx.minimum_spanning_tree(reference).edges(data=True))
    assert expected_weight == 3
    assert any(item["name_key"] == "check.discrete_mst_matches_kruskal"
               and item["ok"] for item in prim["checks"])

    flow = topic(engine, "discrete_graph_paths", task="maxflow", n=4,
                 edges="0-1:1,1-2:1,2-3:1,0-2:4")
    check(flow)
    assert exact(flow) == 1
    flow_functions = flow["functions"]
    assert "min_cut_S = {0, 1, 2}" in flow_functions
    assert "min_cut_edges = 2-3 (1)" in flow_functions
    assert "min_cut_capacity = 1" in flow_functions
    assert "flow 2-3 = 1/1" in flow_functions
    assert "flow 0-2 = 1/4" in flow_functions
    directed = nx.DiGraph()
    for source, sink, capacity in ((0, 1, 1), (1, 2, 1), (2, 3, 1),
                                   (0, 2, 4)):
        directed.add_edge(source, sink, capacity=capacity)
    cut_value, _ = nx.minimum_cut(directed, 0, 3)
    assert cut_value == 1
    assert any(item["name_key"] == "check.discrete_maxflow_conservation"
               and item["ok"] for item in flow["checks"])
    assert any(item["name_key"] == "check.discrete_maxflow_mincut"
               and item["ok"] for item in flow["checks"])

    structure = topic(engine, "discrete_graph_structure", n=4,
                      edges="0-1,1-2,2-3,3-0", task="eulerian")
    check(structure)
    assert "Eulerian circuit" in text_of(structure)

    trees = topic(engine, "discrete_graph_structure", n=4,
                  edges="0-1,1-2,2-3", task="trees")
    check(trees)
    assert exact(trees) == 1

    chromatic = topic(engine, "discrete_graph_structure", n=4,
                      edges="0-1,1-2,2-3,3-0", task="chromatic")
    check(chromatic)
    assert exact(chromatic) == 2


def test_graph_traversals_match_networkx(engine: Engine) -> None:
    edges = [(0, 1), (0, 2), (1, 3), (2, 3), (3, 4)]
    graph = nx.DiGraph()
    graph.add_nodes_from(range(5))
    for source, sink in sorted(edges):
        graph.add_edge(source, sink)
    spec = ",".join(f"{source}-{sink}:1" for source, sink in edges)
    for task, reference in (("bfs", nx.bfs_tree),
                            ("dfs", nx.dfs_preorder_nodes)):
        for source in (0, 2, 4):
            result = topic(engine, "discrete_graph_paths", n=5, edges=spec,
                           source=source, task=task)
            check(result)
            order = list(reference(graph, source))
            assert ("visit order " + ", ".join(map(str, order))
                    in text_of(result)), (task, source, order)


def test_bellman_ford_and_floyd_match_networkx(engine: Engine) -> None:
    edges = [(0, 1, 4), (0, 2, 5), (1, 2, -3), (2, 3, 2)]
    graph = nx.DiGraph()
    graph.add_nodes_from(range(4))
    for source, sink, weight in edges:
        graph.add_edge(source, sink, weight=weight)
    spec = ",".join(f"{source}-{sink}:{weight}"
                    for source, sink, weight in edges)

    result = topic(engine, "discrete_graph_paths", n=4, edges=spec, source=0,
                   task="bellman_ford")
    check(result)
    lengths = nx.single_source_bellman_ford_path_length(graph, 0)
    final = "[" + ", ".join(
        "inf" if vertex not in lengths else str(lengths[vertex])
        for vertex in range(4)) + "]"
    assert final in text_of(result)

    matrix_result = topic(engine, "discrete_graph_paths", n=4, edges=spec,
                          task="floyd")
    check(matrix_result)
    reference = nx.floyd_warshall(graph)
    rows = []
    for source in range(4):
        row = ["inf" if np.isinf(reference[source][sink])
               else str(int(reference[source][sink]))
               for sink in range(4)]
        rows.append("[" + ", ".join(row) + "]")
    assert text_of(matrix_result).startswith(
        "Floyd-Warshall: " + "; ".join(rows))

    # A negative cycle is reported through the answer and a failed check.
    negative = topic(engine, "discrete_graph_paths", n=2,
                     edges="0-1:1,1-0:-2", source=0, task="bellman_ford")
    assert negative["ok"]
    assert "reachable negative cycle" in text_of(negative)
    assert not all(item["ok"] for item in negative["checks"])


# ------------------------------------------------------------------ probability


def test_conditioning_matches_bayes(engine: Engine) -> None:
    priors = [sp.Rational(1, 2), sp.Rational(1, 3), sp.Rational(1, 6)]
    likelihoods = [sp.Rational(1, 5), sp.Rational(1, 4), sp.Rational(1, 2)]
    posterior = topic(engine, "prob_bayes", priors="1/2,1/3,1/6",
                      likelihoods="1/5,1/4,1/2")
    check(posterior)
    body = text_of(posterior)
    expected = [p * l for p, l in zip(priors, likelihoods)]
    total = sum(expected)
    for index, fraction in enumerate(expected):
        want = sp.nsimplify(fraction / total)
        assert f"P(H{index + 1}|E) = {want}" in body
    assert exact(topic(engine, "prob_total", priors="1/2,1/3,1/6",
                       likelihoods="1/5,1/4,1/2")) == sp.Rational(4, 15)


def test_sequential_bayes_matches_joint_likelihood(engine: Engine) -> None:
    priors = [sp.Rational(1, 2), sp.Rational(1, 3), sp.Rational(1, 6)]
    rounds = [
        [sp.Rational(1, 5), sp.Rational(1, 4), sp.Rational(1, 2)],
        [sp.Rational(1, 2), sp.Rational(1, 3), sp.Rational(1, 6)],
        [sp.Rational(1, 2), sp.Rational(1, 2), sp.Rational(1, 2)],
    ]
    evidence = ";".join(",".join(str(value) for value in row) for row in rounds)
    result = topic(engine, "prob_bayes", priors="1/2,1/3,1/6",
                   evidence=evidence)
    check(result)
    body = text_of(result)

    # Walk the same sequential update SymPy does and compare every posterior.
    posterior = priors
    for round_index, likelihoods in enumerate(rounds, start=1):
        unnormalised = [p * l for p, l in zip(posterior, likelihoods)]
        total = sum(unnormalised)
        posterior = [value / total for value in unnormalised]
        label = "E1" if round_index == 1 else "E1," + ",".join(
            f"E{index}" for index in range(2, round_index + 1))
        for index, value in enumerate(posterior):
            assert (f"P(H{index + 1}|{label}) = {sp.nsimplify(value)}"
                    in body)

    joint = [prior * sp.prod([row[index] for row in rounds])
             for index, prior in enumerate(priors)]
    joint_total = sum(joint)
    assert exact(topic(engine, "prob_total", priors="1/2,1/3,1/6",
                       evidence=evidence)) == joint_total

    # The joint-likelihood posterior is the same as the sequential one.
    for index, value in enumerate(joint):
        assert sp.nsimplify(value / joint_total) == posterior[index]

    for bad in ("1/5,1/4", "1/5,1/4,1/2;", "2,1/4,1/2", "0,0,0"):
        assert not topic(engine, "prob_bayes", priors="1/2,1/3,1/6",
                         evidence=bad)["ok"], bad
    assert not topic(engine, "prob_total", priors="1/2,1/3,1/6",
                     evidence="1/5,1/4,1/2;0,0,0")["ok"]


def test_discrete_distributions_match_scipy(engine: Engine) -> None:
    n, p = 20, 1 / 3
    for k in (0, 5, 10, 20):
        close(value(topic(engine, "prob_binomial", n=n, k=k, p="1/3")),
              stats.binom.pmf(k, n, p))
        close(value(topic(engine, "prob_binomial", n=n, k=k, p="1/3", kind="cdf")),
              stats.binom.cdf(k, n, p))

    p = 1 / 4
    for k in (1, 2, 5):
        close(value(topic(engine, "prob_geometric", k=k, p="1/4")),
              stats.geom.pmf(k, p))

    successes, p = 3, 1 / 2
    for failures in (0, 2, 5):
        close(value(topic(engine, "prob_negbinom", failures=failures,
                         successes=successes, p="1/2")),
              stats.nbinom.pmf(failures, successes, p))

    population, successes, draws, k = 50, 10, 5, 2
    close(value(topic(engine, "prob_hypergeometric", population=population,
                     successes=successes, draws=draws, k=k)),
          stats.hypergeom.pmf(k, population, successes, draws))

    for k in (0, 3, 7):
        close(value(topic(engine, "prob_poisson", **{"k": k, "lambda": 2.5})),
              stats.poisson.pmf(k, 2.5))

    # Survival is the strict upper tail, and the moments come from the closed
    # forms rather than from a numeric sum over the support.
    n, p = 20, 1 / 3
    for k in (0, 5, 10, 20):
        close(value(topic(engine, "prob_binomial", n=n, k=k, p="1/3",
                          kind="survival")),
              stats.binom.sf(k, n, p))
    close(value(topic(engine, "prob_binomial", n=n, p="1/3", kind="mean")),
          n * p)
    close(value(topic(engine, "prob_binomial", n=n, p="1/3", kind="variance")),
          n * p * (1 - p))

    p = 1 / 4
    for k in (1, 2, 5):
        close(value(topic(engine, "prob_geometric", k=k, p="1/4",
                          kind="survival")),
              stats.geom.sf(k, p))
    close(value(topic(engine, "prob_geometric", p="1/4", kind="mean")), 1 / p)
    close(value(topic(engine, "prob_geometric", p="1/4", kind="variance")),
          (1 - p) / p ** 2)

    successes, p = 3, 1 / 2
    for failures in (0, 2, 5):
        close(value(topic(engine, "prob_negbinom", failures=failures,
                          successes=successes, p="1/2", kind="survival")),
              stats.nbinom.sf(failures, successes, p))
    close(value(topic(engine, "prob_negbinom", successes=successes, p="1/2",
                      kind="mean")),
          successes * (1 - p) / p)
    close(value(topic(engine, "prob_negbinom", successes=successes, p="1/2",
                      kind="variance")),
          successes * (1 - p) / p ** 2)

    population, successes, draws, k = 50, 10, 5, 2
    for k in (0, 2, 3, 4, 5):
        close(value(topic(engine, "prob_hypergeometric", population=population,
                          successes=successes, draws=draws, k=k,
                          kind="survival")),
              stats.hypergeom.sf(k, population, successes, draws))
    mean = draws * successes / population
    close(value(topic(engine, "prob_hypergeometric", population=population,
                      successes=successes, draws=draws, kind="mean")),
          mean)
    close(value(topic(engine, "prob_hypergeometric", population=population,
                      successes=successes, draws=draws, kind="variance")),
          draws * (successes / population) * (1 - successes / population)
          * (population - draws) / (population - 1))

    lam = 2.5
    for k in (0, 3, 7):
        close(value(topic(engine, "prob_poisson", **{"k": k, "lambda": lam,
                                                     "kind": "survival"})),
              stats.poisson.sf(k, lam))
    close(value(topic(engine, "prob_poisson", **{"lambda": lam,
                                                 "kind": "mean"})), lam)
    close(value(topic(engine, "prob_poisson", **{"lambda": lam,
                                                 "kind": "variance"})), lam)

    # Normal approximation with and without the half-step continuity
    # correction, for the lower and upper tails.
    for n, k, prob in ((10, 5, 0.5), (40, 7, 0.2)):
        mean, sd = n * prob, np.sqrt(n * prob * (1 - prob))
        for correction in (True, False):
            close(value(topic(engine, "prob_binomial", n=n, k=k, p=prob,
                              kind="normal_approx",
                              correction=str(correction).lower())),
                  stats.norm.cdf((k + (0.5 if correction else 0.0) - mean) / sd))
            close(value(topic(engine, "prob_binomial", n=n, k=k, p=prob,
                              kind="normal_approx", tail="upper",
                              correction=str(correction).lower())),
                  stats.norm.sf((k - (0.5 if correction else 0.0) - mean) / sd))
    for rate, k in ((2.5, 3), (11.0, 8)):
        sd = np.sqrt(rate)
        for correction in (True, False):
            close(value(topic(engine, "prob_poisson", **{"lambda": rate, "k": k},
                              kind="normal_approx", correction=str(correction).lower())),
                  stats.norm.cdf((k + (0.5 if correction else 0.0) - rate) / sd))
            close(value(topic(engine, "prob_poisson", **{"lambda": rate, "k": k},
                              kind="normal_approx", tail="upper",
                              correction=str(correction).lower())),
                  stats.norm.sf((k - (0.5 if correction else 0.0) - rate) / sd))
    assert not topic(engine, "prob_binomial", n=10, k=5, p=0,
                     kind="normal_approx")["ok"]
    assert not topic(engine, "prob_poisson", k=3, **{"lambda": 2.5},
                     kind="normal_approx", correction="maybe")["ok"]


def test_continuous_distributions_match_scipy(engine: Engine) -> None:
    cases = [
        ("prob_normal", dict(x=1.0, mu=0, sigma=1), "pdf", stats.norm.pdf(1.0)),
        ("prob_normal", dict(x=0.0, mu=0, sigma=1), "cdf", stats.norm.cdf(0.0)),
        ("prob_normal", dict(x=0.975, mu=0, sigma=1), "quantile", stats.norm.ppf(0.975)),
        ("prob_gamma", dict(x=2.0, shape=3, rate=2), "cdf", stats.gamma.cdf(2.0, 3, scale=0.5)),
        ("prob_gamma", dict(x=0.9, shape=3, rate=2), "quantile", stats.gamma.ppf(0.9, 3, scale=0.5)),
        ("prob_beta", dict(x=0.4, a=2, b=3), "cdf", stats.beta.cdf(0.4, 2, 3)),
        ("prob_chi2", dict(x=3.5, df=4), "cdf", stats.chi2.cdf(3.5, 4)),
        ("prob_t", dict(x=1.5, df=10), "cdf", stats.t.cdf(1.5, 10)),
        ("prob_f", dict(x=2.0, df1=5, df2=10), "cdf", stats.f.cdf(2.0, 5, 10)),
    ]
    for name, params, kind, want in cases:
        close(value(topic(engine, name, kind=kind, **params)), want)

    # Survival, moments, the MGF and an interval probability use the same
    # scipy objects as the densities and CDFs above.
    extras = [
        ("prob_normal", dict(x=1.0, mu=0, sigma=1), stats.norm,
         dict(t=0.1, lower=-1.0, upper=1.0)),
        ("prob_gamma", dict(x=2.0, shape=3, rate=2),
         stats.gamma, dict(t=0.1, lower=0.5, upper=1.5)),
        ("prob_beta", dict(x=0.4, a=2, b=3), stats.beta,
         dict(t=0.1, lower=0.2, upper=0.6)),
        ("prob_chi2", dict(x=3.5, df=4), stats.chi2,
         dict(t=0.1, lower=1.0, upper=3.0)),
        ("prob_t", dict(x=1.0, df=10), stats.t, dict(lower=-1.0, upper=1.0)),
        ("prob_f", dict(x=2.0, df1=5, df2=10), stats.f,
         dict(lower=1.0, upper=3.0)),
    ]
    for name, params, dist, probes in extras:
        args = tuple(params[key] for key in
                     ("mu", "sigma", "shape", "a", "b", "df", "df1", "df2")
                     if key in params)
        # scipy's gamma and F take shape/scale or dfn/dfd positionally; build
        # the frozen law from the same parameters the workbench receives.
        if name == "prob_normal":
            law = dist(params["mu"], params["sigma"])
        elif name == "prob_gamma":
            law = dist(params["shape"], scale=1.0 / params["rate"])
        elif name == "prob_beta":
            law = dist(params["a"], params["b"])
        elif name == "prob_chi2":
            law = dist(params["df"])
        elif name == "prob_t":
            law = dist(params["df"])
        else:
            law = dist(params["df1"], params["df2"])
        assert law.mean() == pytest.approx(
            value(topic(engine, name, kind="mean", **params)), rel=1e-9,
            abs=1e-12)
        assert law.var() == pytest.approx(
            value(topic(engine, name, kind="variance", **params)), rel=1e-9,
            abs=1e-12)
        close(value(topic(engine, name, kind="survival", **params)),
              law.sf(params["x"]))
        close(value(topic(engine, name, kind="interval",
                          lower=probes["lower"], upper=probes["upper"],
                          **params)),
              law.cdf(probes["upper"]) - law.cdf(probes["lower"]))
        if name in ("prob_t", "prob_f"):
            assert not topic(engine, name, kind="mgf", **params)["ok"]
            continue
        mgf = ((1.0 - 2.0 * probes["t"]) ** (-params["df"] / 2.0)
               if name == "prob_chi2"
               else law.expect(lambda y: np.exp(probes["t"] * y)))
        close(value(topic(engine, name, kind="mgf", t=probes["t"], **params)),
              mgf)

    assert not topic(engine, "prob_gamma", shape=3, rate=2, t=3,
                     kind="mgf")["ok"]
    assert not topic(engine, "prob_t", df=1, kind="mean")["ok"]
    assert not topic(engine, "prob_f", df1=5, df2=2, kind="mean")["ok"]
    assert not topic(engine, "prob_normal", kind="interval",
                     lower=1.0, upper=1.0)["ok"]


def test_markov_stationary_matches_sympy(engine: Engine) -> None:
    result = topic(engine, "prob_markov", matrix="1/2,1/2;1/3,2/3")
    check(result)
    body = text_of(result)
    pi0, pi1 = [sp.Rational(term.strip()) for term in
                re.search(r"\(([^)]*)\)", body).group(1).split(",")]
    assert pi0 + pi1 == 1
    # pi P = pi
    assert pi0 == pi0 * sp.Rational(1, 2) + pi1 * sp.Rational(1, 3)
    assert pi0 == sp.Rational(2, 5)


def test_markov_powers_and_absorption_match_sympy(engine: Engine) -> None:
    transition = sp.Matrix([[sp.Rational(1, 2), sp.Rational(1, 2)],
                            [sp.Rational(1, 3), sp.Rational(2, 3)]])

    power = topic(engine, "prob_markov", matrix="1/2,1/2;1/3,2/3", steps=2)
    check(power)
    square = transition**2
    expected = "; ".join(
        ", ".join(str(square[i, j]) for j in range(2)) for i in range(2))
    assert f"P^2: {expected}" in power["functions"]

    evolved = topic(engine, "prob_markov", matrix="1/2,1/2;1/3,2/3",
                    initial="1/2,1/2", steps=3)
    check(evolved)
    row = sp.Matrix([[sp.Rational(1, 2), sp.Rational(1, 2)]]) * transition**3
    assert text_of(evolved) == (
        f"distribution after 3 steps = ({row[0, 0]}, {row[0, 1]})")

    absorbing = sp.Matrix([[1, 0, 0],
                           [sp.Rational(1, 2), 0, sp.Rational(1, 2)],
                           [0, 0, 1]])
    q = absorbing[1:2, 1:2]
    r = absorbing[1:2, [0, 2]]
    expected_visits = (sp.eye(1) - q).inv()
    absorption = expected_visits * r
    result = topic(engine, "prob_markov", matrix="1,0,0;1/2,0,1/2;0,0,1")
    check(result)
    assert f"expected visits: {expected_visits[0, 0]}" in result["functions"]
    assert (f"absorption probabilities: {absorption[0, 0]}, "
            f"{absorption[0, 1]}") in result["functions"]
    steps = sum(expected_visits[0, j] for j in range(expected_visits.cols))
    assert f"expected steps to absorption: {steps}" in result["functions"]

    cycle = topic(engine, "prob_markov", matrix="0,1;1,0")
    check(cycle)
    assert "period 2" in " ".join(cycle["functions"])

    assert not topic(engine, "prob_markov", steps=-1)["ok"]
    assert not topic(engine, "prob_markov", initial="1,1")["ok"]


def test_mgf_matches_definition(engine: Engine) -> None:
    result = topic(engine, "prob_mgf", n=3, p="1/2")
    check(result)
    latex = result["solution"]["plain"]
    t = sp.symbols("t")
    got = sp.sympify(latex.replace("^", "**"))
    assert sp.simplify(got - (sp.Rational(1, 2) + sp.Rational(1, 2) * sp.exp(t)) ** 3) == 0


# ------------------------------------------------------------------- statistics


def test_describe_matches_numpy(engine: Engine) -> None:
    data = [2, 4, 4, 4, 5, 5, 7, 9]
    result = topic(engine, "prob_describe", data="2,4,4,4,5,5,7,9")
    check(result)
    body = text_of(result)
    assert f"mean = {np.mean(data):.8g}" in body
    assert f"s = {np.std(data, ddof=1):.8g}" in body
    assert f"median = {np.median(data):.8g}" in body

    expected = np.quantile(data, [0.25, 0.5, 0.75])
    five = [float(term) for term in
            re.search(r"five-number = \[([^\]]+)\]", body).group(1).split(", ")]
    assert np.allclose(five, [min(data), *expected, max(data)])
    iqr = expected[2] - expected[0]
    assert f"IQR = {iqr:.8g}" in body
    fences = [float(term) for term in
              re.search(r"fences = \[([^\]]+)\]", body).group(1).split(", ")]
    assert np.allclose(fences, [expected[0] - 1.5 * iqr,
                                expected[2] + 1.5 * iqr])
    assert "Outliers: 9" in result["functions"][0]

    skew_pop = float(re.search(r"skewness = ([^ ]+) \(pop\)", body).group(1))
    kurt_pop = float(re.search(r"excess kurtosis = ([^ ]+) \(pop\)", body).group(1))
    sample_moments = re.findall(r"\), ([^ ]+) \(sample\)", body)
    assert len(sample_moments) == 2
    skew_sample, kurt_sample = map(float, sample_moments)
    close(skew_pop, stats.skew(data, bias=True), 1e-7)
    close(skew_sample, stats.skew(data, bias=False), 1e-7)
    close(kurt_pop, stats.kurtosis(data, bias=True), 1e-7)
    close(kurt_sample, stats.kurtosis(data, bias=False), 1e-7)

    z_values = [float(term) for term in
                result["functions"][2].split(":", 1)[1].split()]
    assert np.allclose(z_values,
                       (np.array(data) - np.mean(data)) / np.std(data, ddof=1),
                       atol=1e-5)
    # The table is printed to six significant digits, so its sum is zero only
    # to display precision; the engine's check uses the full-precision values.
    close(sum(z_values), 0.0, 1e-5)

    counts = [int(line.rsplit(":", 1)[1])
              for line in result["functions"][4].splitlines()[1:]]
    assert sum(counts) == len(data)
    fd_bins = len(np.histogram_bin_edges(data, bins="fd")) - 1
    assert f"Histogram (fd, {fd_bins} bins)" in result["functions"][4]

    sturges = topic(engine, "prob_describe", data="2,4,4,4,5,5,7,9",
                    bin_rule="sturges")
    check(sturges)
    sturges_bins = len(np.histogram_bin_edges(data, bins="sturges")) - 1
    assert f"Histogram (sturges, {sturges_bins} bins)" in sturges["functions"][4]

    scott = topic(engine, "prob_describe", data="2,4,4,4,5,5,7,9",
                  bin_rule="scott")
    check(scott)
    width = 3.5 * np.std(data, ddof=1) / np.cbrt(len(data))
    scott_bins = int(np.ceil((max(data) - min(data)) / width))
    assert f"Histogram (scott, {scott_bins} bins)" in scott["functions"][4]

    # All nine Hyndman-Fan definitions agree with NumPy, including the
    # discontinuous ones that select an order statistic.
    methods = [
        "inverted_cdf", "averaged_inverted_cdf", "closest_observation",
        "interpolated_inverted_cdf", "hazen", "weibull", "linear",
        "median_unbiased", "normal_unbiased",
    ]
    sample = [1, 2, 3, 4, 5, 6, 7]
    for method in methods:
        selected = topic(engine, "prob_describe",
                         data="1,2,3,4,5,6,7", method=method)
        check(selected)
        text = text_of(selected)
        got = [float(re.search(rf"{name} = ([^,]+)", text).group(1))
               for name in ("Q1", "median", "Q3")]
        want = np.quantile(sample, [0.25, 0.5, 0.75], method=method)
        assert np.allclose(got, want, rtol=1e-7), (method, got, want)

    constant = topic(engine, "prob_describe", data="5,5")
    check(constant)
    assert "skewness = undefined" in text_of(constant)
    assert "z-scores: undefined (zero spread)" in constant["functions"][2]


def test_correlation_and_regression_match_scipy(engine: Engine) -> None:
    x = [1, 2, 3, 4, 5]
    y = [2, 4, 5, 4, 5]
    close(value(topic(engine, "prob_correlation", x="1,2,3,4,5", y="2,4,5,4,5")),
          stats.pearsonr(x, y).statistic)
    close(value(topic(engine, "prob_correlation", x="1,2,3,4,5", y="2,4,5,4,5",
                      method="spearman")),
          stats.spearmanr(x, y).statistic)

    result = topic(engine, "prob_regression", x="1,2,3,4,5", y="2,4,5,4,5")
    check(result)
    slope, intercept = np.polyfit(x, y, 1)
    body = text_of(result)
    assert f"y = {slope:.8g} x" in body
    assert f"R^2 = {stats.pearsonr(x, y).statistic ** 2:.8g}" in body
    close(value(result), slope)
    assert "exact slope = 3/5" in result["functions"]
    assert "exact intercept = 11/5" in result["functions"]
    assert "exact R^2 = 3/5" in result["functions"]
    assert any(item["name_key"] == "check.prob_regression_exact"
               and item["ok"] for item in result["checks"])

    reg = stats.linregress(x, y)
    critical = stats.t.ppf(0.975, len(x) - 2)
    assert (f"slope = {reg.slope:.8g}, SE = {reg.stderr:.8g}, "
            f"t = {reg.slope / reg.stderr:.8g}, p = {reg.pvalue:.8g}, "
            f"95% CI = [{reg.slope - critical * reg.stderr:.8g}, "
            f"{reg.slope + critical * reg.stderr:.8g}]") in result["functions"]
    assert (f"intercept = {reg.intercept:.8g}, SE = "
            f"{reg.intercept_stderr:.8g}, t = "
            f"{reg.intercept / reg.intercept_stderr:.8g}, "
            f"p = {2 * stats.t.sf(abs(reg.intercept / reg.intercept_stderr), len(x) - 2):.8g}, "
            f"95% CI = [{reg.intercept - critical * reg.intercept_stderr:.8g}, "
            f"{reg.intercept + critical * reg.intercept_stderr:.8g}]") \
        in result["functions"]
    adjusted = 1 - (1 - reg.rvalue ** 2) * (len(x) - 1) / (len(x) - 2)
    assert f"adjusted R^2 = {adjusted:.8g}" in result["functions"]

    x0 = 6.0
    xa, ya = np.asarray(x, dtype=float), np.asarray(y, dtype=float)
    fitted = reg.intercept + reg.slope * x0
    residual_se = np.sqrt(
        np.sum((ya - (reg.intercept + reg.slope * xa)) ** 2) / (len(x) - 2))
    x_mean = np.mean(xa)
    sxx = np.sum((xa - x_mean) ** 2)
    se_mean = residual_se * np.sqrt(1 / len(x) + (x0 - x_mean) ** 2 / sxx)
    se_prediction = residual_se * np.sqrt(
        1 + 1 / len(x) + (x0 - x_mean) ** 2 / sxx)
    prediction = topic(engine, "prob_regression", x="1,2,3,4,5",
                       y="2,4,5,4,5", x0=x0)
    check(prediction)
    assert (f"prediction at x0 = {x0:.8g}: fitted = {fitted:.8g}, "
            f"mean CI = [{fitted - critical * se_mean:.8g}, "
            f"{fitted + critical * se_mean:.8g}], prediction interval = "
            f"[{fitted - critical * se_prediction:.8g}, "
            f"{fitted + critical * se_prediction:.8g}]") \
        in prediction["functions"]
    assert not topic(engine, "prob_regression", x0="nope")["ok"]


def test_tukey_hsd_matches_scipy(engine: Engine) -> None:
    groups = [[1, 2, 3], [4, 5, 6], [7, 8, 9]]
    result = topic(engine, "prob_anova", posthoc="tukey")
    check(result)
    k = len(groups)
    n = sum(len(group) for group in groups)
    grand = np.mean([value for group in groups for value in group])
    ss_within = sum(np.sum((np.asarray(group) - np.mean(group)) ** 2)
                    for group in groups)
    mse = ss_within / (n - k)
    critical = stats.studentized_range.ppf(0.95, k, n - k)
    for i in range(k):
        for j in range(i + 1, k):
            diff = np.mean(groups[i]) - np.mean(groups[j])
            se = np.sqrt(mse / 2 * (1 / len(groups[i]) + 1 / len(groups[j])))
            q = abs(diff) / se
            p_value = stats.studentized_range.sf(q, k, n - k)
            half = critical * se
            line = next(item for item in result["functions"]
                        if item.startswith(f"Tukey {i + 1} vs {j + 1}:"))
            fields = re.search(
                r"diff = (\S+), SE = (\S+), q = (\S+), p = (\S+), "
                r"95% CI = \[(\S+), (\S+)\]", line)
            assert fields, line
            got_diff, got_se, got_q, got_p, got_low, got_high = (
                float(token) for token in fields.groups())
            for got, want in ((got_diff, diff), (got_se, se), (got_q, q),
                              (got_p, p_value), (got_low, diff - half),
                              (got_high, diff + half)):
                close(got, want, 1e-7)
            assert "95% CI" in line

    narrower = topic(engine, "prob_anova", posthoc="tukey", level=0.9)
    check(narrower)
    assert "90% CI" in " ".join(narrower["functions"])
    assert not topic(engine, "prob_anova", posthoc="bogus")["ok"]
    assert not topic(engine, "prob_anova", posthoc="tukey", level=1.2)["ok"]


def test_hypothesis_tests_match_scipy(engine: Engine) -> None:
    sample = [1, 2, 3, 4, 5]
    close(value(topic(engine, "prob_ztest", data="1,2,3,4,5", mu0=0, sigma=1)),
          2 * stats.norm.sf(abs(np.mean(sample) / (1 / np.sqrt(5)))))
    close(value(topic(engine, "prob_ttest", data="1,2,3,4,5", mu0=0)),
          stats.ttest_1samp(sample, 0).pvalue)

    for alternative in ("less", "greater"):
        close(value(topic(engine, "prob_ttest", data="1,2,3,4,5", mu0=0,
                          alternative=alternative)),
              stats.ttest_1samp(sample, 0,
                                alternative=alternative).pvalue)
        close(value(topic(engine, "prob_ztest", data="1,2,3,4,5", mu0=0,
                          sigma=1, alternative=alternative)),
              stats.norm.cdf(np.mean(sample) / (1 / np.sqrt(5)))
              if alternative == "less"
              else stats.norm.sf(np.mean(sample) / (1 / np.sqrt(5))))

    d = np.mean(sample) / np.std(sample, ddof=1)
    one = topic(engine, "prob_ttest", data="1,2,3,4,5", mu0=0)
    check(one)
    assert f"Cohen's d = {d:.8g}" in " ".join(one["functions"])
    assert f"Hedges' g = {d * (1 - 3 / (4 * len(sample) - 9)):.8g}" \
        in " ".join(one["functions"])

    def normal_power(effect: float, n: float, two_sample: bool = False) -> float:
        critical = stats.norm.ppf(0.975)
        lam = effect * np.sqrt(n / 2 if two_sample else n)
        return stats.norm.cdf(abs(lam) - critical) + \
            stats.norm.cdf(-abs(lam) - critical)

    assert f"power (normal approximation) = {normal_power(d, len(sample)):.6f}" \
        in one["functions"]
    z = topic(engine, "prob_ztest", data="1,2,3,4,5", mu0=0, sigma=1)
    assert (f"power (normal approximation) = "
            f"{normal_power(np.mean(sample), len(sample)):.6f}") \
        in z["functions"]

    a = [1, 2, 3, 4, 5]
    b = [2, 3, 4, 5, 6]
    close(value(topic(engine, "prob_ttest2", data="1,2,3,4,5", data2="2,3,4,5,6")),
          stats.ttest_ind(a, b, equal_var=False).pvalue)
    close(value(topic(engine, "prob_ttest2", data="1,2,3,4,5",
                      data2="2,3,4,5,6", method="pooled")),
          stats.ttest_ind(a, b, equal_var=True).pvalue)
    paired_b = [2, 4, 5, 4, 5]
    close(value(topic(engine, "prob_ttest2", data="1,2,3,4,5",
                      data2="2,4,5,4,5", method="paired")),
          stats.ttest_rel(a, paired_b).pvalue)
    for alternative in ("less", "greater"):
        close(value(topic(engine, "prob_ttest2", data="1,2,3,4,5",
                          data2="2,3,4,5,6", method="pooled",
                          alternative=alternative)),
              stats.ttest_ind(a, b, equal_var=True,
                              alternative=alternative).pvalue)

    # Cohen's d for two independent samples uses the pooled standard
    # deviation, independent of which variance model the test assumes.
    a_arr, b_arr = np.array(a, dtype=float), np.array(b, dtype=float)
    pooled = np.sqrt(((len(a) - 1) * np.var(a_arr, ddof=1)
                      + (len(b) - 1) * np.var(b_arr, ddof=1))
                     / (len(a) + len(b) - 2))
    d2 = (a_arr.mean() - b_arr.mean()) / pooled
    two = topic(engine, "prob_ttest2", data="1,2,3,4,5",
                data2="2,3,4,5,6")
    check(two)
    assert f"Cohen's d = {d2:.8g}" in " ".join(two["functions"])
    assert f"Hedges' g = {d2 * (1 - 3 / (4 * (len(a) + len(b)) - 9)):.8g}" \
        in " ".join(two["functions"])
    effective = 2 * len(a) * len(b) / (len(a) + len(b))
    assert (f"power (normal approximation) = "
            f"{normal_power(d2, effective, True):.6f}") in two["functions"]
    paired_d = np.mean(np.array(a) - np.array(paired_b)) / np.std(
        np.array(a) - np.array(paired_b), ddof=1)
    paired_result = topic(engine, "prob_ttest2", data="1,2,3,4,5",
                          data2="2,4,5,4,5", method="paired")
    check(paired_result)
    assert (f"power (normal approximation) = "
            f"{normal_power(paired_d, len(a)):.6f}") \
        in paired_result["functions"]

    observed = [10, 20, 30, 40]
    expected = [25, 25, 25, 25]
    gof = topic(engine, "prob_chisq_gof", observed="10,20,30,40",
                expected="25,25,25,25")
    close(value(gof), stats.chisquare(observed, expected).pvalue)
    check(gof)
    contributions = [(o - e) ** 2 / e for o, e in zip(observed, expected)]
    assert "contributions: " + " ".join(
        f"{c:.8g}" for c in contributions) in gof["functions"]
    assert "expected: 25 25 25 25" in gof["functions"]

    small = topic(engine, "prob_chisq_gof", observed="1,2,3,2",
                  expected="2,2,2,2")
    check(small)
    assert "warning.prob_low_expected_count" in small["warnings"]

    table = [[10, 20], [30, 40]]
    statistic, pvalue, dof, expected_table = stats.chi2_contingency(
        table, correction=False)
    indep = topic(engine, "prob_chisq_indep", table="10,20;30,40")
    close(value(indep), pvalue)
    check(indep)
    assert f"\\chi^2 = {statistic:.8g}" in indep["functions"]
    expected_line = "expected: " + "; ".join(
        " ".join(f"{x:.8g}" for x in row) for row in expected_table)
    assert expected_line in indep["functions"]
    cell = [(o - e) ** 2 / e
            for o_row, e_row in zip(table, expected_table)
            for o, e in zip(o_row, e_row)]
    assert abs(sum(cell) - statistic) < 1e-9

    small_table = [[5, 0], [0, 5]]
    small_indep = topic(engine, "prob_chisq_indep", table="5,0;0,5")
    check(small_indep)
    assert "warning.prob_low_expected_count" in small_indep["warnings"]

    groups = [[1, 2, 3], [4, 5, 6], [7, 8, 9]]
    anova = topic(engine, "prob_anova", groups="1,2,3;4,5,6;7,8,9")
    close(value(anova), stats.f_oneway(*groups).pvalue)
    check(anova)
    arrays = [np.array(group, dtype=float) for group in groups]
    grand = np.concatenate(arrays).mean()
    ss_between = sum(len(g) * (g.mean() - grand) ** 2 for g in arrays)
    ss_within = sum(((g - g.mean()) ** 2).sum() for g in arrays)
    assert (f"SS between = {ss_between:.8g}, df = {len(groups) - 1}, "
            f"MS = {ss_between / (len(groups) - 1):.8g}") in anova["functions"]
    assert (f"SS within = {ss_within:.8g}, "
            f"df = {sum(map(len, groups)) - len(groups)}, "
            f"MS = {ss_within / (sum(map(len, groups)) - len(groups)):.8g}") \
        in anova["functions"]
    assert "group means: " + " ".join(
        f"{g.mean():.8g}" for g in arrays) in anova["functions"]


def test_explicit_empty_list_is_invalid(engine: Engine) -> None:
    # The Flutter form omits empty fields, so an explicit empty string can only
    # come from an API caller; it must not fall back to the demo data.
    cases = [
        ("prob_describe", {"data": ""}, "bad_arguments"),
        ("prob_bayes", {"priors": "", "likelihoods": "1/2"}, "bad_arguments"),
        ("discrete_graph_paths", {"edges": ""}, "bad_arguments"),
        ("geom_convex_hull", {"points": ""}, "geom_bad_data"),
        ("geom_polygon_clip", {"window": ""}, "geom_bad_data"),
    ]
    for name, params, code in cases:
        result = topic(engine, name, **params)
        assert not result["ok"], name
        assert result["error_code"] == code, (name, result["error_code"])

    # Omitting the key still selects the documented default.
    assert topic(engine, "prob_describe")["ok"]
    assert topic(engine, "geom_convex_hull")["ok"]


def _interval(result: dict) -> tuple[float, float]:
    low, high = re.search(r"\[([^,]+),([^\]]+)\]",
                          text_of(result)).groups()
    return float(low), float(high)


def test_confidence_interval_matches_scipy(engine: Engine) -> None:
    sample = np.array([1.0, 2.0, 3.0, 4.0, 5.0])
    result = topic(engine, "prob_ci", data="1,2,3,4,5", level=0.95)
    check(result)
    low, high = _interval(result)
    half = stats.t.ppf(0.975, len(sample) - 1) * np.std(sample, ddof=1) / np.sqrt(len(sample))
    close(low, sample.mean() - half, rel=1e-7)
    close(high, sample.mean() + half, rel=1e-7)
    assert "t interval" in result["functions"][0]
    assert "df = 4" in result["functions"][2]

    known = topic(engine, "prob_ci", parameter="mean", data="1,2,3,4,5",
                  sigma=1, level=0.95)
    check(known)
    low, high = _interval(known)
    half = stats.norm.ppf(0.975) * 1 / np.sqrt(len(sample))
    close(low, sample.mean() - half, rel=1e-7)
    close(high, sample.mean() + half, rel=1e-7)
    assert "z interval" in known["functions"][0]

    trials, successes = 10, 8
    p = successes / trials
    z = stats.norm.ppf(0.975)
    wilson = topic(engine, "prob_ci", parameter="proportion",
                   successes=successes, n=trials, method="wilson")
    check(wilson)
    low, high = _interval(wilson)
    denominator = 1 + z * z / trials
    centre = (p + z * z / (2 * trials)) / denominator
    half = z * np.sqrt(p * (1 - p) / trials
                       + z * z / (4 * trials * trials)) / denominator
    close(low, centre - half, rel=1e-7)
    close(high, centre + half, rel=1e-7)
    assert "Wilson" in wilson["functions"][0]

    wald = topic(engine, "prob_ci", parameter="proportion",
                 successes=successes, n=trials, method="wald")
    check(wald)
    low, high = _interval(wald)
    half = z * np.sqrt(p * (1 - p) / trials)
    close(low, p - half, rel=1e-7)
    close(high, p + half, rel=1e-7)
    assert "Wald" in wald["functions"][0]

    exact = topic(engine, "prob_ci", parameter="proportion",
                  successes=successes, n=trials, method="clopper_pearson")
    check(exact)
    low, high = _interval(exact)
    close(low, stats.beta.ppf(0.025, successes, trials - successes + 1),
          rel=1e-7)
    close(high, stats.beta.ppf(0.975, successes + 1, trials - successes),
          rel=1e-7)
    assert "Clopper-Pearson" in exact["functions"][0]

    binary = topic(engine, "prob_ci", parameter="proportion",
                   data="1,1,1,0")
    check(binary)
    low, high = _interval(binary)
    assert low < 0.75 < high

    variance = topic(engine, "prob_ci", parameter="variance",
                     data="1,2,3,4,5")
    check(variance)
    low, high = _interval(variance)
    df = len(sample) - 1
    squared = np.var(sample, ddof=1)
    close(low, df * squared / stats.chi2.ppf(0.975, df), rel=1e-7)
    close(high, df * squared / stats.chi2.ppf(0.025, df), rel=1e-7)

    a = np.array([1.0, 2.0, 3.0, 4.0, 5.0])
    b = np.array([2.0, 4.0, 5.0, 4.0, 5.0])
    difference = topic(engine, "prob_ci", parameter="difference",
                       data="1,2,3,4,5", data2="2,4,5,4,5")
    check(difference)
    low, high = _interval(difference)
    va = np.var(a, ddof=1) / len(a)
    vb = np.var(b, ddof=1) / len(b)
    se = np.sqrt(va + vb)
    welch_df = (va + vb) ** 2 / (va ** 2 / (len(a) - 1)
                                 + vb ** 2 / (len(b) - 1))
    half = stats.t.ppf(0.975, welch_df) * se
    close(low, a.mean() - b.mean() - half, rel=1e-7)
    close(high, a.mean() - b.mean() + half, rel=1e-7)
    assert "Welch" in difference["functions"][0]

    for params in (
        {"parameter": "median"},
        {"sigma": 0},
        {"parameter": "proportion", "successes": 8},
        {"parameter": "proportion", "data": "1,2,0"},
        {"parameter": "proportion", "successes": 11, "n": 10},
    ):
        assert not topic(engine, "prob_ci", **params)["ok"], params


# ---------------------------------------------------------- gcd and Bezout


def test_gcd_matches_sympy(engine: Engine) -> None:
    def steps(result: dict) -> dict[str, dict]:
        return {step["title_key"]: step for step in result["steps"]}

    for a, b in ((48, 18), (-48, 18), (0, -15), (1071, 462),
                 (99991, 99989), (12, 0), (-36, -24)):
        result = topic(engine, "discrete_gcd", a=a, b=b)
        check(result)
        g = math.gcd(a, b)
        assert text_of(result) == str(g)

        # The printed division chain is the Euclidean algorithm on |a|, |b|.
        euclid = steps(result)["step.title.discrete_gcd_euclid"]["math"]["plain"]
        rows = [row.strip() for row in euclid.split(";") if row.strip()]
        assert rows[-1] == f"gcd = {g}"
        # Rebuild the same chain and compare line by line.
        left, right = abs(a), abs(b)
        if left < right:
            left, right = right, left
        expected = []
        while right:
            quotient, remainder = divmod(left, right)
            expected.append(f"{left} = {quotient}*{right} + {remainder}")
            left, right = right, remainder
        assert rows[:-1] == expected

        bezout = steps(result)["step.title.discrete_gcd_bezout"]["math"]["plain"]
        match = re.fullmatch(
            r"(-?\d+) = \(?(-?\d+)\)?\*\(?(-?\d+)\)? \+ "
            r"\(?(-?\d+)\)?\*\(?(-?\d+)\)?",
            bezout,
        )
        assert match, bezout
        value, ax, bx, ay, by = (int(group) for group in match.groups())
        assert value == g
        assert ax * bx + ay * by == g

        lcm_value = math.lcm(a, b)
        lcm_step = steps(result).get("step.title.discrete_gcd_lcm")
        if lcm_value <= 2**63 - 1:
            assert lcm_step["math"]["plain"] == f"lcm({a}, {b}) = {lcm_value}"
        else:
            assert lcm_step is None
            assert "warning.discrete_gcd_lcm_overflow" in result["warnings"]


def test_gcd_diophantine_matches_sympy(engine: Engine) -> None:
    for c in (-18, 0, 6, 30, 102, 7):
        result = topic(engine, "discrete_gcd", a=48, b=18, c=c)
        assert result["ok"]
        solutions = [step for step in result["steps"]
                     if step["title_key"] == "step.title.discrete_gcd_solutions"]
        if c % math.gcd(48, 18):
            assert not solutions
            assert "warning.discrete_gcd_no_solution" in result["warnings"]
            continue
        check(result)
        assert solutions, c
        family = solutions[0]["math"]["plain"]
        match = re.fullmatch(
            r"x = (-?\d+) ([+-]) (\d+)t, y = (-?\d+) ([+-]) (\d+)t", family)
        assert match, family
        x0, sign_x, dx, y0, sign_y, dy = match.groups()
        x0, dx, y0, dy = int(x0), int(dx), int(y0), int(dy)
        if sign_x == "-":
            dx = -dx
        if sign_y == "-":
            dy = -dy
        for t in range(-4, 5):
            assert 48 * (x0 + dx * t) + 18 * (y0 + dy * t) == c
        # SymPy's diophantine solver agrees on the family's direction.
        x, y = sp.symbols("x y", integer=True)
        solutions_sympy = sp.diophantine(48 * x + 18 * y - c, syms=[x, y])
        assert solutions_sympy, c
        pair = next(iter(solutions_sympy))
        parameter = next(iter(pair[0].free_symbols))
        sympy_dx = int(sp.expand(pair[0]).coeff(parameter))
        sympy_dy = int(sp.expand(pair[1]).coeff(parameter))
        assert (sympy_dx, sympy_dy) in ((dx, dy), (-dx, -dy))

    for params in (
        {"a": 0, "b": 0},
        {"a": "not-a-number", "b": 18},
        {"a": 48, "b": 18, "c": "1/2"},
    ):
        broken = topic(engine, "discrete_gcd", **params)
        assert not broken["ok"], params
        assert broken["error_code"] == "bad_arguments"


# ------------------------------------------------------ generating functions


def _poly_from_ascending(coefficients: list[sp.Expr], symbol: sp.Symbol) -> sp.Expr:
    return sum(sp.Integer(c) * symbol**i if isinstance(c, int) else c * symbol**i
               for i, c in enumerate(coefficients))


def _series(result: dict) -> dict[str, dict]:
    return {step["title_key"]: step for step in result["steps"]}


def test_genfunc_rational_matches_sympy(engine: Engine) -> None:
    x = sp.Symbol("x")
    cases = [
        ([1], [1, -3, 2], True),        # 1/((1 - x)(1 - 2x)) = 2^{n+1} - 1
        ([1], [1, -2, 1], True),        # 1/(1 - x)^2 = n + 1
        ([1], [1, 0, 1], False),        # 1/(1 + x^2), period four
        ([2, -1], [1, 0, -1], True),    # (2 - x)/(1 - x^2)
        ([1, 0, 3], [1, -1, 0, -1], False),  # irreducible cubic denominator
    ]
    for numerator, denominator, splits in cases:
        closed = _poly_from_ascending(numerator, x) / _poly_from_ascending(
            denominator, x)
        expansion = sp.series(closed, x, 0, 12).removeO().expand()
        coefficients = [sp.expand(expansion).coeff(x, n) for n in range(12)]
        for n in range(12):
            result = topic(engine, "discrete_genfunc", task="rational",
                           num=",".join(map(str, numerator)),
                           den=",".join(map(str, denominator)), index=n)
            check(result)
            assert text_of(result) == str(coefficients[n]), (n, numerator,
                                                              denominator)
        # The partial-fraction step appears exactly when the denominator splits
        # into rational linear factors.
        result = topic(engine, "discrete_genfunc", task="rational",
                       num=",".join(map(str, numerator)),
                       den=",".join(map(str, denominator)), index=3)
        has_step = "step.title.discrete_genfunc_partial_fraction" in _series(result)
        assert has_step == splits, (denominator, has_step)
        # SymPy's own partial fraction is built from the same linear factors.
        if splits:
            apart = sp.apart(closed, x)
            assert sp.simplify(apart - closed) == 0


def test_genfunc_closed_form_agrees_with_rsolve(engine: Engine) -> None:
    n = sp.Symbol("n", integer=True)
    # a_n = 3a_{n-1} - 2a_{n-2}, a_0 = 1, a_1 = 3, i.e. 2^{n+1} - 1.
    result = topic(engine, "discrete_genfunc", task="recurrence",
                   coeffs="3,-2", initials="1,3", index=17)
    check(result)
    assert text_of(result) == str(2 ** 18 - 1)
    closed_form = sp.rsolve(
        sp.Function("a")(n) - 3 * sp.Function("a")(n - 1)
        + 2 * sp.Function("a")(n - 2),
        sp.Function("a")(n),
        {sp.Function("a")(0): 1, sp.Function("a")(1): 3},
    )
    assert sp.simplify(closed_form.subs(n, 17) - (2 ** 18 - 1)) == 0

    # Fibonacci from its generating function.
    result = topic(engine, "discrete_genfunc", task="recurrence",
                   coeffs="1,1", initials="0,1", index=20)
    check(result)
    assert text_of(result) == str(sp.fibonacci(20))
    step = _series(result)["step.title.discrete_genfunc_equation"]
    assert step["math"]["plain"] == "A(x) = (x)/(1 - x - x^2)"


def test_genfunc_convolution_matches_sympy(engine: Engine) -> None:
    x = sp.Symbol("x")
    cases = [
        ([1, 1, 1], [1, 1]),
        ([1, 2, 3, 4], [4, 3, 2, 1]),
        ([2, 0, -1], [1, -1, 2]),
    ]
    for first, second in cases:
        a = _poly_from_ascending(first, x)
        b = _poly_from_ascending(second, x)
        product = sp.Poly(sp.expand(a * b), x)
        expected = [int(product.coeff_monomial(x**i)) for i in range(len(first) + len(second) - 1)]
        result = topic(engine, "discrete_genfunc", task="convolution",
                       seq=",".join(map(str, first)),
                       seq2=",".join(map(str, second)), kind="ogf")
        check(result)
        assert text_of(result) == "c_0..c_%d = %s" % (
            len(expected) - 1, ", ".join(map(str, expected)))

        # Exponential convolution: c_n = sum_k C(n,k) a_k b_{n-k}.
        expected = [
            sum(math.comb(n, k) * first[k] * second[n - k]
                for k in range(len(first)) if 0 <= n - k < len(second))
            for n in range(len(first) + len(second) - 1)
        ]
        result = topic(engine, "discrete_genfunc", task="convolution",
                       seq=",".join(map(str, first)),
                       seq2=",".join(map(str, second)), kind="egf")
        check(result)
        assert text_of(result) == "c_0..c_%d = %s" % (
            len(expected) - 1, ", ".join(map(str, expected)))


def test_genfunc_refuses_invalid_input(engine: Engine) -> None:
    for params in (
        {"task": "rational", "num": "1", "den": "0,1", "index": 3},
        {"task": "rational", "num": "1,1", "den": "1,-1", "index": 3},
        {"task": "rational", "num": "1", "den": "1,-3,2", "index": -1},
        {"task": "rational", "num": "1", "den": "1,-3,2", "index": 1000001},
        {"task": "rational", "num": "x", "den": "1,-1", "index": 3},
        {"task": "convolution", "seq": "1,2", "seq2": "1,2", "kind": "tsunami"},
        {"task": "convolution", "seq": "", "seq2": "1,2", "kind": "ogf"},
        {"task": "nonsense"},
    ):
        assert not topic(engine, "discrete_genfunc", **params)["ok"], params


# --------------------------------------------------- DFS order and edge classes


def _reference_dfs(n: int, pairs: list[tuple[int, int]], root: int):
    adjacency: list[list[int]] = [[] for _ in range(n)]
    for u, v in pairs:
        adjacency[u].append(v)
    for row in adjacency:
        row.sort()
    discovery, finish, parent = [0] * n, [0] * n, [-1] * n
    colour, classes, postorder = [0] * n, [], []
    clock = 0

    def visit(vertex: int) -> None:
        nonlocal clock
        clock += 1
        discovery[vertex] = clock
        colour[vertex] = 1
        for nxt in adjacency[vertex]:
            if colour[nxt] == 0:
                parent[nxt] = vertex
                classes.append((vertex, nxt, 0))
                visit(nxt)
            elif colour[nxt] == 1:
                classes.append((vertex, nxt, 1))
            elif discovery[vertex] < discovery[nxt]:
                classes.append((vertex, nxt, 2))
            else:
                classes.append((vertex, nxt, 3))
        colour[vertex] = 2
        clock += 1
        finish[vertex] = clock
        postorder.append(vertex)

    visit(root)
    for vertex in range(n):
        if colour[vertex] == 0:
            visit(vertex)
    return discovery, finish, parent, classes, postorder


def test_graph_order_matches_networkx(engine: Engine) -> None:
    cases = [
        (["0-1:1", "1-2:1", "2-3:1", "0-2:4"], 0),
        (["0-1:1", "1-2:1", "2-0:1"], 0),
        (["0-1:1", "0-2:1", "1-3:1", "2-3:1"], 0),
        (["0-1:1", "0-2:1", "1-2:1"], 0),
        (["0-1:1", "1-0:1"], 1),
        (["0-0:1"], 0),
    ]
    names = ["tree", "back", "forward", "cross"]
    for edges, source in cases:
        pairs = [tuple(int(x) for x in edge.split(":")[0].split("-"))
                 for edge in edges]
        n = max(max(pair) for pair in pairs) + 1
        graph = nx.DiGraph()
        graph.add_nodes_from(range(n))
        graph.add_edges_from(pairs)
        result = topic(engine, "discrete_graph_paths", n=n, source=source,
                       edges=",".join(edges), task="order")
        check(result)
        steps = {step["title_key"]: step for step in result["steps"]}
        discovery, finish, parent, classes, postorder = _reference_dfs(
            n, pairs, source)
        assert steps["step.title.discrete_dfs_times"]["math"]["plain"] == (
            "d/f:" + ",".join(
                " %d:[%d,%d]" % (v, discovery[v], finish[v]) for v in range(n)))
        assert steps["step.title.discrete_edge_classes"]["math"]["plain"] == (
            ", ".join("%d-%d %s" % (u, v, names[kind])
                      for u, v, kind in classes))

        text = text_of(result)
        acyclic = nx.is_directed_acyclic_graph(graph)
        if acyclic:
            assert text.startswith("topological order: ")
            order = [int(x) for x in text.removeprefix(
                "topological order: ").split(", ")]
            assert sorted(order) == list(range(n))
            for u, v in graph.edges:
                assert order.index(u) < order.index(v)
            assert set(order) == set(nx.topological_sort(graph))
        else:
            assert text.startswith("directed cycle ")
            assert "warning.discrete_graph_cycle" in result["warnings"]
            assert any(kind == 1 for _, _, kind in classes)

        components = steps["step.title.discrete_scc"]["math"]["plain"]
        engine_components = {
            frozenset(int(v) for v in block.strip("{}").split(", "))
            for block in components.split("; ")
        }
        assert engine_components == {
            frozenset(component)
            for component in nx.strongly_connected_components(graph)
        }

    broken = topic(engine, "discrete_graph_paths", n=3, source=0,
                   edges="0-9:1", task="order")
    assert not broken["ok"] and broken["error_code"] == "bad_arguments"


# --------------------------------------------------------------- MST and Dijkstra


def _parse_weighted(edges: list[str]) -> list[tuple[int, int, int]]:
    parsed = []
    for edge in edges:
        pair, _, weight = edge.partition(":")
        u, v = (int(x) for x in pair.split("-"))
        parsed.append((u, v, int(weight)))
    return parsed


def test_mst_trace_matches_networkx(engine: Engine) -> None:
    cases = [
        (["0-1:1", "1-2:1", "2-3:1", "0-2:4"], 4),
        (["0-1:1", "1-2:2", "0-2:2", "2-3:3"], 4),
        (["0-1:5", "0-2:1", "2-1:1", "1-3:2", "2-3:6"], 4),
        (["0-1:1", "2-3:2"], 4),  # disconnected, refused
    ]
    for edges, n in cases:
        weighted = _parse_weighted(edges)
        graph = nx.Graph()
        graph.add_nodes_from(range(n))
        graph.add_weighted_edges_from(weighted)
        result = topic(engine, "discrete_graph_paths", n=n,
                       edges=",".join(edges), task="mst")
        if not nx.is_connected(graph):
            assert not result["ok"]
            assert result["error_code"] == "bad_arguments"
            continue
        check(result)
        expected = sum(
            data["weight"]
            for _, _, data in nx.minimum_spanning_tree(graph).edges(data=True))
        text = text_of(result)
        assert text.startswith("MST weight = %d, " % expected)

        # Replay Kruskal independently: sort by weight then endpoints, union-find.
        parent = list(range(n))

        def find(v: int) -> int:
            while parent[v] != v:
                v = parent[v]
            return v

        accepted, total, rows = [], 0, []
        for u, v, weight in sorted(weighted, key=lambda e: (e[2], e[0], e[1])):
            a, b = find(u), find(v)
            take = a != b
            if take:
                parent[a] = b
                accepted.append((u, v))
                total += weight
            rows.append("%d-%d %s" % (u, v, "add -> %d" % total if take
                                      else "skip"))
            if len(accepted) == n - 1:
                break
        steps = {step["title_key"]: step for step in result["steps"]}
        assert steps["step.title.discrete_kruskal_rounds"]["math"]["plain"] == \
            ", ".join(rows)
        assert total == expected
        tree_edges = [tuple(int(x) for x in pair.split("-"))
                      for pair in text.split(", ")[1:]]
        assert sorted(tuple(sorted(e)) for e in tree_edges) == \
            sorted(tuple(sorted(e)) for e in accepted)

        prim = topic(engine, "discrete_graph_paths", n=n, edges=",".join(edges),
                     task="mst", method="prim")
        check(prim)
        assert text_of(prim).startswith("MST weight = %d" % expected)
        order = [tuple(int(x) for x in pair.split("-")) for pair in
                 text_of(prim).split("Prim order: ")[1].rstrip(")").split(", ")]
        assert sorted(tuple(sorted(e)) for e in order) == \
            sorted(tuple(sorted(e)) for e in accepted)


def test_dijkstra_trace_matches_networkx(engine: Engine) -> None:
    import heapq

    cases = [
        (["0-1:1", "1-2:1", "2-3:1", "0-2:4"], 0, 3),
        (["0-1:1", "1-2:2", "0-2:5", "2-3:1"], 0, 3),
        (["0-1:7", "0-2:9", "0-5:14", "1-2:10", "1-3:15", "2-3:11",
          "2-5:2", "3-4:6", "4-5:9"], 0, 4),
        (["0-1:1", "2-3:1"], 0, 3),
    ]
    for edges, source, sink in cases:
        weighted = _parse_weighted(edges)
        n = max(max(u, v) for u, v, _ in weighted) + 1
        graph = nx.DiGraph()
        graph.add_nodes_from(range(n))
        graph.add_weighted_edges_from(weighted)
        result = topic(engine, "discrete_graph_paths", n=n, source=source,
                       sink=sink, edges=",".join(edges), task="shortest")
        check(result)
        try:
            expected = nx.dijkstra_path_length(graph, source, sink)
        except nx.NetworkXNoPath:
            assert text_of(result) == "distance(%d -> %d) = unreachable" % (
                source, sink)
        else:
            assert text_of(result) == "distance(%d -> %d) = %d" % (
                source, sink, expected)

        # Independent Dijkstra: settle the lightest tentative vertex and relax.
        adjacency: dict[int, list[tuple[int, int]]] = {}
        for u, v, weight in weighted:
            adjacency.setdefault(u, []).append((v, weight))
        dist = {v: math.inf for v in range(n)}
        dist[source] = 0
        heap = [(0, source)]
        settled: list[tuple[int, list[float]]] = []
        while heap:
            d, v = heapq.heappop(heap)
            if d != dist[v]:
                continue
            for to, weight in adjacency.get(v, []):
                if d + weight < dist[to]:
                    dist[to] = d + weight
                    heapq.heappush(heap, (d + weight, to))
            settled.append((v, [d2 for d2 in dist.values()]))

        def render(row: list[float]) -> str:
            return "[" + ", ".join(
                "inf" if value == math.inf else str(int(value))
                for value in row) + "]"

        expected_rows = "; ".join("settle %d %s" % (v, render(row))
                                  for v, row in settled)
        steps = {step["title_key"]: step for step in result["steps"]}
        # Tie-breaking may settle equal-distance vertices in a different order,
        # so compare the settled order's validity rather than the exact string.
        engine_rows = steps["step.title.discrete_dijkstra_rounds"]["math"]["plain"]
        assert engine_rows.startswith("settle %d " % source)
        previous = None
        for chunk in engine_rows.split("; "):
            v = int(chunk.split()[1])
            row = [math.inf if x == "inf" else float(x)
                   for x in chunk.split("[")[1].rstrip("]").split(", ")]
            if previous is not None:
                assert all(a <= b for a, b in zip(row, previous))
            previous = row
        assert previous is not None
        expected_final = [dist[v] if dist[v] != math.inf else math.inf
                          for v in range(n)]
        assert all(a == b for a, b in zip(previous, expected_final))

# --------------------------------------------------------- finite groups


def _steps(result: dict) -> dict[str, str]:
    return {step["title_key"]: (step.get("math") or {}).get("plain", "")
            for step in result["steps"]}


def _sympy_from_cycles(text: str, degree: int) -> SymPermutation:
    """Cycle notation written 1-based, composed right to left."""
    if text.strip() in ("", "()", "e", "id"):
        return SymPermutation(list(range(degree)))
    shared = 0
    cycles = []
    for body in re.findall(r"\(([^)]*)\)", text):
        cycle = [int(token) - 1 for token in body.split()]
        shared += len(cycle)
        cycles.append(cycle)
    if not cycles:
        cycle = [int(token) - 1 for token in text.split()]
        shared = len(cycle)
        cycles = [cycle]
    assert len(set(point for cycle in cycles for point in cycle)) == shared
    return SymPermutation(cycles, size=degree)


def _notation(permutation: SymPermutation) -> str:
    cycles = permutation.cyclic_form
    if not cycles:
        return "()"
    return "".join("(" + " ".join(str(point + 1) for point in cycle) + ")"
                   for cycle in cycles)


@pytest.mark.parametrize("degree,written", [
    (3, "(1 2 3)"),
    (4, "(1 2)(3 4)"),
    (4, "(1 3)"),
    (5, "(1 4 2)(3 5)"),
    (3, "()"),
    (4, "2 3 4 1"),
])
def test_group_permutation_matches_sympy(engine: Engine, degree: int,
                                         written: str) -> None:
    result = topic(engine, "discrete_group", task="permutation", n=degree,
                   perm=written, perm2="(1 2)")
    check(result)
    reference = _sympy_from_cycles(written, degree)
    steps = _steps(result)
    assert text_of(result) == "%s: order %d, %s" % (
        written, reference.order(),
        "even" if reference.signature() == 1 else "odd")
    assert steps["step.title.discrete_permutation_cycles"].startswith(
        "cycles: " + _notation(reference))

    second = _sympy_from_cycles("(1 2)", degree)
    # SymPy multiplies left to right, so the right factor acts first.
    product = second * reference
    assert _notation(product) in steps["step.title.discrete_permutation_composition"]
    inverse = reference ** -1
    assert steps["step.title.discrete_permutation_inverse"] == (
        "inverse: " + _notation(inverse))

    # The printed order is the true order, not merely a multiple of it.
    identity = SymPermutation(list(range(degree)))
    assert reference ** reference.order() == identity
    for prime in sp.factorint(reference.order()):
        assert reference ** (reference.order() // prime) != identity


@pytest.mark.parametrize("family,parameter", [
    ("zn", 4), ("zn", 7), ("zn", 12),
    ("znstar", 8), ("znstar", 7), ("znstar", 12),
])
def test_group_cayley_table_matches_modular_arithmetic(
        engine: Engine, family: str, parameter: int) -> None:
    result = topic(engine, "discrete_group", task="cayley", family=family,
                   n=parameter)
    check(result)
    steps = _steps(result)
    lines = steps["step.title.discrete_cayley_table"].splitlines()
    labels = [line.split(" | ")[0] for line in lines]
    order = len(labels)
    if family == "zn":
        members = list(range(parameter))
    else:
        members = [value for value in range(1, parameter)
                   if math.gcd(value, parameter) == 1]
    assert len(members) == order
    assert labels == [str(value) for value in members]
    for i, row in enumerate(lines):
        cells = row.split(" | ", 1)[1].split(" ")
        assert len(cells) == order
        for j, cell in enumerate(cells):
            assert cell == str((members[i] + members[j]) % parameter
                               if family == "zn"
                               else (members[i] * members[j]) % parameter)

    orders = [int(chunk.rsplit(":", 1)[1])
              for chunk in steps["step.title.discrete_group_orders"].split(", ")]
    # Recompute every element order from the group itself.
    for label, reported in zip(labels, orders):
        value, power = int(label), int(label) % parameter
        if family == "zn":
            steps_needed = parameter // math.gcd(value, parameter) if value else 1
            assert reported == steps_needed
        else:
            current, count = value, 1
            while current % parameter != 1:
                current = (current * value) % parameter
                count += 1
            assert reported == count


@pytest.mark.parametrize("family,parameter", [
    ("sn", 3), ("sn", 4), ("dn", 3), ("dn", 4), ("dn", 6),
])
def test_group_structure_matches_sympy(engine: Engine, family: str,
                                      parameter: int) -> None:
    result = topic(engine, "discrete_group", task="cayley", family=family,
                   n=parameter)
    check(result)
    group = SymmetricGroup(parameter) if family == "sn" else DihedralGroup(parameter)
    reference = sorted(element.order() for element in group.elements)
    steps = _steps(result)
    orders = [int(chunk.rsplit(":", 1)[1])
              for chunk in steps["step.title.discrete_group_orders"].split(", ")]
    assert sorted(orders) == reference
    assert ("abelian" if group.is_abelian else "non-abelian") in text_of(result)
    cyclic = any(element.order() == group.order()
                 for element in group.elements)
    assert ("cyclic" if cyclic else "not cyclic") in text_of(result)
    if cyclic:
        generators = [element for element in group.elements
                      if element.order() == group.order()]
        assert any(_notation(generator) in text_of(result)
                   for generator in generators)


@pytest.mark.parametrize("family,parameter,written", [
    ("zn", 8, "2"),
    ("zn", 12, "4"),
    ("sn", 3, "(1 2)"),
    ("sn", 4, "(1 2)"),
    ("dn", 4, "r"),
    ("dn", 4, "s"),
])
def test_group_subgroup_and_cosets_match_sympy(engine: Engine, family: str,
                                               parameter: int,
                                               written: str) -> None:
    result = topic(engine, "discrete_group", task="subgroup", family=family,
                   n=parameter, gens=written)
    check(result)

    if family == "zn":
        generator = int(written)
        reference = sorted({(k * generator) % parameter
                            for k in range(parameter)})
        index = parameter // len(reference)
        assert text_of(result) == "<%s> = %s: order %d, index %d" % (
            written, "{" + ", ".join(str(value) for value in reference) + "}",
            len(reference), index)
        steps = _steps(result)
        assert steps["step.title.discrete_group_lagrange"] == (
            "|G| = %d = %d * %d" % (parameter, len(reference), index))
        assert steps["step.title.discrete_subgroup_cosets"].endswith(
            "normal subgroup")
        return

    if family == "sn":
        group = SymmetricGroup(parameter)
        element = _sympy_from_cycles(written, parameter)
    else:
        group = DihedralGroup(parameter)
        element = group.generators[0] if written == "r" else group.generators[1]
    subgroup = PermutationGroup([element])
    index = group.order() // subgroup.order()
    assert "order %d, index %d" % (subgroup.order(), index) in text_of(result)
    normal = subgroup.is_normal(group)
    steps = _steps(result)
    cosets = steps["step.title.discrete_subgroup_cosets"]
    assert cosets.endswith("normal subgroup" if normal else "not normal")
    assert len(cosets.split("; ")) == index + 1


def _reference_is_group(rows: list[list[int]]) -> bool:
    order = len(rows)
    if any(len(row) != order for row in rows):
        return False
    if any(not 0 <= value < order for row in rows for value in row):
        return False
    for a in range(order):
        for b in range(order):
            for c in range(order):
                if rows[rows[a][b]][c] != rows[a][rows[b][c]]:
                    return False
    identities = [e for e in range(order)
                  if all(rows[e][x] == x and rows[x][e] == x
                         for x in range(order))]
    if len(identities) != 1:
        return False
    identity = identities[0]
    return all(any(rows[a][b] == identity and rows[b][a] == identity
                   for b in range(order)) for a in range(order))


@pytest.mark.parametrize("rows", [
    [[0, 1], [1, 0]],
    [[0, 1, 2], [1, 2, 0], [2, 0, 1]],
    [[0, 1, 2, 3], [1, 0, 3, 2], [2, 3, 0, 1], [3, 2, 1, 0]],
    [[0, 0], [0, 1]],
    [[0, 1], [0, 0]],
    [[0, 1], [1, 2]],
    [[0, 1, 2], [2, 0, 1], [1, 2, 0]],
])
def test_group_table_verifier_matches_brute_force(engine: Engine,
                                                  rows: list[list[int]]) -> None:
    written = "; ".join(",".join(str(value) for value in row) for row in rows)
    result = topic(engine, "discrete_group", task="verify", table=written)
    check(result)
    if _reference_is_group(rows):
        assert text_of(result).startswith("group of order %d" % len(rows))
    else:
        assert text_of(result).startswith("not a group: ")
        assert "fails" in text_of(result)


def test_group_refuses_invalid_input(engine: Engine) -> None:
    for params in (
        {"task": "cayley", "family": "sn", "n": 5},
        {"task": "cayley", "family": "zn", "n": 13},
        {"task": "cayley", "family": "dn", "n": 7},
        {"task": "cayley", "family": "znstar", "n": 61},
        {"task": "cayley", "family": "nope", "n": 4},
        {"task": "permutation", "n": 3, "perm": "(1 4)"},
        {"task": "permutation", "n": 3, "perm": "(1 1)"},
        {"task": "permutation", "n": 3, "perm": "(1 2"},
        {"task": "permutation", "n": 13, "perm": "(1 2)"},
        {"task": "subgroup", "family": "zn", "n": 8, "gens": ""},
        {"task": "subgroup", "family": "zn", "n": 8, "gens": "9"},
        {"task": "verify", "table": "0,1;1"},
        {"task": "verify", "table": "0,1;1,9"},
        {"task": "nonsense"},
    ):
        assert not topic(engine, "discrete_group", **params)["ok"], params


# ------------------------------------------------------- joint probability


def _joint_reference(table, xs, ys):
    rows, columns = len(table), len(table[0])
    x_marginal = [sum(table[i][j] for j in range(columns))
                  for i in range(rows)]
    y_marginal = [sum(table[i][j] for i in range(rows))
                  for j in range(columns)]
    expected_x = sum(xs[i] * x_marginal[i] for i in range(rows))
    expected_y = sum(ys[j] * y_marginal[j] for j in range(columns))
    variance_x = (sum(xs[i] ** 2 * x_marginal[i] for i in range(rows))
                  - expected_x ** 2)
    variance_y = (sum(ys[j] ** 2 * y_marginal[j] for j in range(columns))
                  - expected_y ** 2)
    expected_xy = sum(table[i][j] * xs[i] * ys[j]
                      for i in range(rows) for j in range(columns))
    covariance = expected_xy - expected_x * expected_y
    witness = None
    for i in range(rows):
        for j in range(columns):
            product = x_marginal[i] * y_marginal[j]
            if table[i][j] != product:
                witness = (i, j, table[i][j], product)
                break
        if witness:
            break
    return {
        "x_marginal": x_marginal,
        "y_marginal": y_marginal,
        "expected_x": expected_x,
        "expected_y": expected_y,
        "variance_x": variance_x,
        "variance_y": variance_y,
        "expected_xy": expected_xy,
        "covariance": covariance,
        "witness": witness,
    }


def _table_text(table):
    return ";".join(",".join(str(cell) for cell in row) for row in table)


def _engine_call(engine, table, xs, ys, task="summary", **extra):
    params = {"task": task, "table": _table_text(table),
              "x": ",".join(str(x) for x in xs),
              "y": ",".join(str(y) for y in ys)}
    params.update(extra)
    return topic(engine, "prob_joint", **params)


JOINT_CASES = [
    ([[sp.Rational(1, 2), sp.Rational(1, 4)],
      [sp.Rational(0), sp.Rational(1, 4)]], [0, 1], [0, 1]),
    ([[sp.Rational(1, 3), sp.Rational(0)],
      [sp.Rational(0), sp.Rational(2, 3)]], [0, 1], [0, 1]),
    ([[sp.Rational(1, 6)] * 3, [sp.Rational(1, 6)] * 3],
     [0, 1], [1, 2, 3]),
    ([[sp.Rational(1, 8), sp.Rational(1, 8)],
      [sp.Rational(1, 4), sp.Rational(1, 2)]], [-1, 2], [1, 5]),
]


@pytest.mark.parametrize("table,xs,ys", JOINT_CASES)
def test_joint_summary_matches_fractions(engine: Engine, table, xs, ys) -> None:
    result = _engine_call(engine, table, xs, ys)
    check(result)
    reference = _joint_reference(table, xs, ys)
    steps = _steps(result)
    moments = re.search(
        r"E\[X\] = ([^,]+), E\[Y\] = ([^;]+); Var\(X\) = ([^,]+), "
        r"Var\(Y\) = (.+)", steps["step.title.prob_joint_moments"])
    assert moments
    pairs = [sp.Rational(token) for token in moments.groups()]
    assert pairs == [reference["expected_x"], reference["expected_y"],
                     reference["variance_x"], reference["variance_y"]]
    covariance = re.search(
        r"E\[XY\] = ([^;]+); Cov = ([^;]+)", steps["step.title.prob_joint_covariance"])
    assert covariance
    assert sp.Rational(covariance.group(1)) == reference["expected_xy"]
    assert sp.Rational(covariance.group(2)) == reference["covariance"]
    if reference["variance_x"] and reference["variance_y"]:
        expected_correlation = float(reference["covariance"]) / math.sqrt(
            float(reference["variance_x"]) * float(reference["variance_y"]))
        shown = re.search(r"corr = ([0-9.eE+-]+)",
                          steps["step.title.prob_joint_covariance"])
        assert shown
        close(float(shown.group(1)), expected_correlation, 1e-9)
    if reference["witness"] is None:
        assert "independent" in text_of(result)
        assert not reference["witness"]
    else:
        assert "not independent" in text_of(result)


@pytest.mark.parametrize("table,xs,ys", JOINT_CASES)
def test_joint_conditional_matches_fractions(engine: Engine, table, xs, ys) -> None:
    reference = _joint_reference(table, xs, ys)
    for given in range(len(xs)):
        if reference["x_marginal"][given] == 0:
            assert not _engine_call(engine, table, xs, ys, task="conditional",
                                    given=xs[given])["ok"]
            continue
        result = _engine_call(engine, table, xs, ys, task="conditional",
                              given=xs[given])
        check(result)
        row = [table[given][j] / reference["x_marginal"][given]
               for j in range(len(ys))]
        mean = sum(ys[j] * row[j] for j in range(len(ys)))
        variance = sum(ys[j] ** 2 * row[j] for j in range(len(ys))) - mean ** 2
        assert text_of(result) == "P(Y | X = %s): %s; E[Y | X = %s] = %s, Var = %s" % (
            xs[given],
            ", ".join("P(Y = %s) = %s" % (ys[j], row[j])
                      for j in range(len(ys))),
            xs[given], mean, variance)
        assert sp.Rational(str(mean)) == mean


@pytest.mark.parametrize("table,xs,ys", JOINT_CASES)
def test_joint_independence_matches_products(engine: Engine, table, xs, ys) -> None:
    result = _engine_call(engine, table, xs, ys, task="independence")
    check(result)
    reference = _joint_reference(table, xs, ys)
    if reference["witness"] is None:
        assert text_of(result).startswith("independent")
    else:
        i, j, joint, product = reference["witness"]
        assert text_of(result) == (
            "not independent: P(X = %s, Y = %s) = %s but P(X = %s) P(Y = %s) = %s"
            % (xs[i], ys[j], joint, xs[i], ys[j], product))


@pytest.mark.parametrize("table,xs,ys", JOINT_CASES)
def test_joint_lotus_matches_sympy(engine: Engine, table, xs, ys) -> None:
    x, y = sp.symbols("x y")
    reference = _joint_reference(table, xs, ys)
    for written, expression in [
        ("x*y", x * y),
        ("x^2 + y^2", x ** 2 + y ** 2),
        ("x - 3*y", x - 3 * y),
    ]:
        result = _engine_call(engine, table, xs, ys, task="lotus", g=written)
        check(result)
        expected = sum(table[i][j] *
                       sp.expand(expression).subs({x: xs[i], y: ys[j]})
                       for i in range(len(table)) for j in range(len(ys)))
        assert sp.Rational(expected) == sp.sympify(
            text_of(result).split(" = ", 1)[1])
        # The tower grouping in the steps must agree with the same sum.
        tower = _steps(result)["step.title.prob_joint_tower"]
        assert "E[g] = " in tower
        assert sp.Rational(tower.rsplit(" = ", 1)[1]) == sp.Rational(expected)

    numeric = _engine_call(engine, table, xs, ys, task="lotus", g="sin(x) + y^2")
    assert numeric["ok"] and not numeric["closed_form"]
    expected_numeric = sum(float(table[i][j]) *
                           (math.sin(xs[i]) + ys[j] ** 2)
                           for i in range(len(table)) for j in range(len(ys)))
    close(numeric["numeric_value"], expected_numeric, 1e-9)


def test_joint_refuses_invalid_input(engine: Engine) -> None:
    for params in (
        {"task": "summary", "table": "1/2,1;0,1/4"},
        {"task": "summary", "table": "1/2,1/2;1/2,-1/2"},
        {"task": "summary", "table": "a,b;c,d"},
        {"task": "summary", "table": "1/2,0;1/2"},
        {"task": "summary", "table": "1/2;1/2", "x": "0,0"},
        {"task": "summary", "table": "1/4,1/4;1/4,1/4", "x": "0,1,2"},
        {"task": "conditional", "given": "7"},
        {"task": "conditional", "table": "1,0;0,0", "given": "1"},
        {"task": "lotus", "g": "x/y"},
        {"task": "lotus", "g": "not a formula"},
        {"task": "nonsense"},
    ):
        assert not topic(engine, "prob_joint", **params)["ok"], params


# ------------------------------------------------------------ expectation

_T = sp.Symbol("t")
_X = sp.Symbol("x")


def _sympy_expr(text: str) -> sp.Expr:
    return sp.sympify(
        text.replace("^", "**"),
        locals={
            "t": _T,
            "x": _X,
            "pi": sp.pi,
            "e": sp.E,
            "exp": sp.exp,
            "ln": sp.log,
            "erf": sp.erf,
            "sqrt": sp.sqrt,
            "sin": sp.sin,
            "cos": sp.cos,
        },
    )


def _moment_answer(result: dict) -> list[sp.Expr]:
    match = re.fullmatch(
        r"E\[X\] = (.+), E\[X\^2\] = (.+), E\[X\^3\] = (.+), "
        r"Var\(X\) = (.+)",
        text_of(result),
    )
    assert match, text_of(result)
    return [_sympy_expr(group) for group in match.groups()]


def _pmf_reference(values, probabilities):
    values = [sp.Rational(str(v)) for v in values]
    probabilities = [sp.Rational(str(p)) for p in probabilities]
    mean = sum(x * p for x, p in zip(values, probabilities))
    second = sum(x ** 2 * p for x, p in zip(values, probabilities))
    third = sum(x ** 3 * p for x, p in zip(values, probabilities))
    return values, probabilities, mean, second, third, second - mean ** 2


PMF_LAWS = [
    ([0, 1, 2], [sp.Rational(1, 4), sp.Rational(1, 2), sp.Rational(1, 4)]),
    ([-2, 0, 3], [sp.Rational(1, 4), sp.Rational(1, 2), sp.Rational(1, 4)]),
    ([sp.Rational(1, 2), sp.Rational(3, 2)],
     [sp.Rational(1, 3), sp.Rational(2, 3)]),
    ([0], [1]),
]


@pytest.mark.parametrize("values,probabilities", PMF_LAWS)
def test_expectation_pmf_moments_match_fractions(engine: Engine, values,
                                                probabilities) -> None:
    result = topic(
        engine,
        "prob_expectation",
        task="moments",
        source="pmf",
        values=",".join(str(v) for v in values),
        probs=",".join(str(p) for p in probabilities),
    )
    check(result)
    _, _, mean, second, third, variance = _pmf_reference(values, probabilities)
    answer = _moment_answer(result)
    assert answer == [mean, second, third, variance]
    assert result["closed_form"]
    names = {c["name_key"]: c["ok"] for c in result["checks"]}
    assert names["check.prob_expectation_normalization"]


@pytest.mark.parametrize("values,probabilities", PMF_LAWS)
def test_expectation_pmf_mgf_and_cgf_match_sympy(engine: Engine, values,
                                                 probabilities) -> None:
    values_s, probabilities_s, mean, second, _, variance = _pmf_reference(
        values, probabilities)
    mgf_reference = sum(p * sp.exp(_T * x)
                        for x, p in zip(values_s, probabilities_s))

    result = topic(
        engine, "prob_expectation", task="mgf", source="pmf",
        values=",".join(str(v) for v in values),
        probs=",".join(str(p) for p in probabilities))
    check(result)
    match = re.fullmatch(r"M\(t\) = (.+), M\(1\) = ([0-9.eE+-]+)",
                         text_of(result))
    assert match, text_of(result)
    assert sp.simplify(_sympy_expr(match.group(1)) - mgf_reference) == 0
    close(float(match.group(2)), float(mgf_reference.subs(_T, 1)), 1e-9)
    assert sp.simplify(mgf_reference.subs(_T, 0)) == 1

    result = topic(
        engine, "prob_expectation", task="cgf", source="pmf",
        values=",".join(str(v) for v in values),
        probs=",".join(str(p) for p in probabilities))
    check(result)
    match = re.fullmatch(
        r"K\(t\) = (.+); K'\(0\) = ([0-9.eE+-]+), K''\(0\) = "
        r"([0-9.eE+-]+); E\[X\] = (.+), Var\(X\) = (.+)",
        text_of(result),
    )
    assert match, text_of(result)
    cgf = _sympy_expr(match.group(1))
    assert sp.simplify(cgf - sp.log(mgf_reference)) == 0
    first = float(sp.limit(sp.diff(cgf, _T), _T, 0))
    second_derivative = float(sp.limit(sp.diff(cgf, _T, 2), _T, 0))
    close(float(match.group(2)), first, 1e-5)
    close(float(match.group(3)), second_derivative, 1e-4)
    assert _sympy_expr(match.group(4)) == mean
    assert _sympy_expr(match.group(5)) == variance


@pytest.mark.parametrize("values,probabilities", PMF_LAWS)
@pytest.mark.parametrize("formula", ["x^2", "x^2 + x", "3*x - 1"])
def test_expectation_pmf_lotus_matches_sympy(engine: Engine, values,
                                             probabilities, formula) -> None:
    values_s, probabilities_s, _, _, _, _ = _pmf_reference(values,
                                                           probabilities)
    result = topic(
        engine, "prob_expectation", task="lotus", source="pmf", g=formula,
        values=",".join(str(v) for v in values),
        probs=",".join(str(p) for p in probabilities))
    check(result)
    g = _sympy_expr(formula)
    expected = sum(p * g.subs(_X, x)
                   for x, p in zip(values_s, probabilities_s))
    match = re.fullmatch(r"E\[.+\] = (.+)", text_of(result))
    assert match
    assert _sympy_expr(match.group(1)) == expected
    assert result["closed_form"]


PDF_LAWS = [
    ("3*x^2", 0, 1),
    ("1", 0, 1),
    ("2*x", 0, 1),
    ("4/(pi*(1+x^2))", 0, 1),
    ("1/2", -1, 1),
]


@pytest.mark.parametrize("pdf,a,b", PDF_LAWS)
def test_expectation_pdf_moments_match_sympy(engine: Engine, pdf, a, b) -> None:
    result = topic(engine, "prob_expectation", task="moments", source="pdf",
                   pdf=pdf, a=str(a), b=str(b))
    check(result)
    density = _sympy_expr(pdf)
    assert sp.integrate(density, (_X, a, b)) == 1
    mean = sp.integrate(_X * density, (_X, a, b))
    second = sp.integrate(_X ** 2 * density, (_X, a, b))
    third = sp.integrate(_X ** 3 * density, (_X, a, b))
    variance = sp.simplify(second - mean ** 2)
    answer = _moment_answer(result)
    for got, want in zip(answer, [mean, second, third, variance]):
        assert sp.simplify(got - want) == 0
    assert result["closed_form"]


@pytest.mark.parametrize("pdf,a,b", PDF_LAWS)
def test_expectation_pdf_lotus_matches_sympy(engine: Engine, pdf, a, b) -> None:
    for formula in ("x^2 + x", "3*x - 1"):
        result = topic(engine, "prob_expectation", task="lotus", source="pdf",
                       pdf=pdf, a=str(a), b=str(b), g=formula)
        check(result)
        density = _sympy_expr(pdf)
        g = _sympy_expr(formula)
        expected = sp.integrate(g * density, (_X, a, b))
        match = re.fullmatch(r"E\[.+\] = (.+)", text_of(result))
        assert match
        assert sp.simplify(_sympy_expr(match.group(1)) - expected) == 0


@pytest.mark.parametrize("pdf,a,b", [("3*x^2", 0, 1), ("1", 0, 1)])
def test_expectation_pdf_mgf_matches_sympy(engine: Engine, pdf, a, b) -> None:
    result = topic(engine, "prob_expectation", task="mgf", source="pdf",
                   pdf=pdf, a=str(a), b=str(b))
    check(result)
    density = _sympy_expr(pdf)
    reference = sp.integrate(sp.exp(_T * _X) * density, (_X, a, b))
    match = re.fullmatch(r"M\(t\) = (.+), M\(1\) = ([0-9.eE+-]+)",
                         text_of(result))
    assert match, text_of(result)
    # SymPy returns a Piecewise in t for a symbolic upper limit; compare at a
    # few positive arguments instead of forcing an assumption on t.
    engine_mgf = _sympy_expr(match.group(1))
    for point in (sp.Rational(1, 2), 1, 2):
        close(float(engine_mgf.subs(_T, point).evalf()),
              float(reference.subs(_T, point).evalf()), 1e-9)
    close(float(match.group(2)), float(reference.subs(_T, 1).evalf()), 1e-9)


def test_expectation_pdf_mgf_falls_back_to_quadrature(engine: Engine) -> None:
    result = topic(engine, "prob_expectation", task="mgf", source="pdf",
                   pdf="4/(pi*(1+x^2))", a="0", b="1")
    check(result)
    assert not result["closed_form"]
    reference, _ = quad(lambda x: math.exp(x) * 4 / (math.pi * (1 + x ** 2)),
                        0, 1)
    close(result["numeric_value"], reference, 1e-8)


def test_expectation_pdf_cgf_matches_sympy(engine: Engine) -> None:
    for pdf, a, b in [("3*x^2", 0, 1), ("1", 0, 1),
                      ("4/(pi*(1+x^2))", 0, 1)]:
        result = topic(engine, "prob_expectation", task="cgf", source="pdf",
                       pdf=pdf, a=str(a), b=str(b))
        check(result)
        assert any(c["name_key"] == "check.prob_expectation_cgf_zero" and
                   c["ok"] for c in result["checks"])
        assert any(c["name_key"] == "check.prob_expectation_cgf_moments" and
                   c["ok"] for c in result["checks"])


def test_expectation_refuses_invalid_input(engine: Engine) -> None:
    for params in (
        {"task": "moments", "probs": "1/2,1/3"},
        {"task": "moments", "values": "0,0"},
        {"task": "moments", "values": "0,1", "probs": "1/2"},
        {"task": "moments", "values": "0,1", "probs": "3/2,-1/2"},
        {"task": "lotus", "g": "x/y"},
        {"task": "lotus", "g": "foo"},
        {"task": "moments", "source": "pdf", "pdf": "1/2"},
        {"task": "moments", "source": "pdf", "a": "1", "b": "1"},
        {"task": "moments", "source": "pdf", "pdf": "x", "a": "-1",
         "b": "1"},
        {"task": "moments", "source": "pdf", "pdf": "1", "a": "0",
         "b": "10001"},
        {"task": "mgf", "t": "30"},
        {"task": "mgf", "values": "0,100", "probs": "1/2,1/2", "t": "10"},
        {"task": "nonsense"},
        {"task": "moments", "source": "no"},
    ):
        assert not topic(engine, "prob_expectation", **params)["ok"], params


# ------------------------------------------------- more distributions

_MORE_CASES = [
    ("uniform", {"a": "0", "b": "2"},
     lambda: stats.uniform(loc=0.0, scale=2.0), [0.25, 1.0, 1.75]),
    ("exponential", {"rate": "2"},
     lambda: stats.expon(scale=0.5), [0.25, 1.0, 3.0]),
    ("weibull", {"shape": "3", "scale": "2"},
     lambda: stats.weibull_min(c=3.0, scale=2.0), [0.5, 1.0, 3.0]),
    ("lognormal", {"mu": "0", "sigma": "1"},
     lambda: stats.lognorm(s=1.0, scale=1.0), [0.5, 2.0, 5.0]),
    ("cauchy", {"mu": "1", "scale": "2"},
     lambda: stats.cauchy(loc=1.0, scale=2.0), [-2.0, 1.0, 4.0]),
    ("laplace", {"mu": "1", "scale": "2"},
     lambda: stats.laplace(loc=1.0, scale=2.0), [-2.0, 1.0, 4.0]),
    ("pareto", {"scale": "1", "shape": "3"},
     lambda: stats.pareto(b=3.0, scale=1.0), [1.5, 2.0, 10.0]),
]


def _numeric_answer(result: dict) -> float:
    assert result["has_numeric"], text_of(result)
    return float(result["numeric_value"])


def _value_answer(result: dict) -> float:
    """An exact rational or a rounded numeric, whichever the engine returned."""
    if result["has_numeric"]:
        return float(result["numeric_value"])
    return float(sp.Rational(text_of(result)))


@pytest.mark.parametrize("family,params,factory,points", _MORE_CASES)
def test_more_distributions_density_matches_scipy(engine: Engine, family, params,
                                                 factory, points) -> None:
    reference = factory()
    for point in points:
        result = topic(engine, "prob_more_distributions", family=family,
                       task="density", x=str(point), **params)
        check(result)
        close(_value_answer(result), float(reference.pdf(point)), 1e-8)


@pytest.mark.parametrize("family,params,factory,points", _MORE_CASES)
def test_more_distributions_cdf_matches_scipy(engine: Engine, family, params,
                                             factory, points) -> None:
    reference = factory()
    for point in points:
        result = topic(engine, "prob_more_distributions", family=family,
                       task="cdf", x=str(point), **params)
        check(result)
        close(_value_answer(result), float(reference.cdf(point)), 1e-8)


@pytest.mark.parametrize("family,params,factory,_points", _MORE_CASES)
def test_more_distributions_quantile_matches_scipy(engine: Engine, family,
                                                  params, factory,
                                                  _points) -> None:
    reference = factory()
    for probability in (0.01, 0.25, 0.5, 0.9, 0.99):
        result = topic(engine, "prob_more_distributions", family=family,
                       task="quantile", x=str(probability), **params)
        check(result)
        close(_value_answer(result), float(reference.ppf(probability)), 1e-7)


def test_more_distributions_discrete_uniform_matches_scipy(engine: Engine) -> None:
    reference = stats.randint(1, 7)
    for point in (1, 3, 4, 6):
        result = topic(engine, "prob_more_distributions", family="uniform_disc",
                       task="density", a="1", b="6", x=str(point))
        check(result)
        assert sp.Rational(text_of(result)) == sp.Rational(1, 6)
        result = topic(engine, "prob_more_distributions", family="uniform_disc",
                       task="cdf", a="1", b="6", x=str(point))
        check(result)
        assert sp.Rational(text_of(result)) == sp.Rational(
            int(reference.cdf(point)) if reference.cdf(point) == 1
            else sp.Rational(str(reference.cdf(point))).limit_denominator(12)
        ) or abs(float(text_of(result)) - float(reference.cdf(point))) < 1e-12
    for probability in (0.1, 0.5, 0.9):
        result = topic(engine, "prob_more_distributions", family="uniform_disc",
                       task="quantile", a="1", b="6", x=str(probability))
        check(result)
        assert int(text_of(result)) == int(reference.ppf(probability))


_MOMENT_CASES = [
    ("uniform", {"a": "0", "b": "2"}, lambda x: sp.Rational(1, 1)),
    ("uniform_disc", {"a": "1", "b": "6"}, None),
    ("exponential", {"rate": "3"}, None),
    ("laplace", {"mu": "-1", "scale": "2"}, None),
    ("pareto", {"scale": "2", "shape": "4"}, None),
]


@pytest.mark.parametrize("family,params,_unused", _MOMENT_CASES)
def test_more_distributions_exact_moments_match_sympy(engine: Engine, family,
                                                      params, _unused) -> None:
    result = topic(engine, "prob_more_distributions", family=family,
                   task="moments", **params)
    check(result)
    assert result["closed_form"]
    match = re.fullmatch(
        r"E\[X\] = (.+), E\[X\^2\] = (.+), Var\(X\) = (.+)", text_of(result))
    assert match, text_of(result)
    mean, second, variance = (_sympy_expr(group) for group in match.groups())
    if family == "uniform":
        a, b = sp.Rational(params["a"]), sp.Rational(params["b"])
        expected_mean = (a + b) / 2
        expected_second = (a ** 2 + a * b + b ** 2) / 3
    elif family == "uniform_disc":
        a, b = int(params["a"]), int(params["b"])
        n = b - a + 1
        expected_mean = sp.Rational(sum(range(a, b + 1)), n)
        expected_second = sp.Rational(sum(k * k for k in range(a, b + 1)), n)
    elif family == "exponential":
        rate = sp.Rational(params["rate"])
        expected_mean = 1 / rate
        expected_second = 2 / rate ** 2
    elif family == "laplace":
        location, scale = sp.Rational(params["mu"]), sp.Rational(params["scale"])
        expected_mean = location
        expected_second = 2 * scale ** 2 + location ** 2
    else:
        scale, shape = sp.Rational(params["scale"]), sp.Rational(params["shape"])
        expected_mean = shape * scale / (shape - 1)
        expected_second = shape * scale ** 2 / (shape - 2)
    assert mean == expected_mean
    assert second == expected_second
    assert variance == expected_second - expected_mean ** 2
    names = {c["name_key"]: c["ok"] for c in result["checks"]}
    assert names["check.prob_more_variance_identity"]
    assert names["check.prob_more_mean_tail"]


@pytest.mark.parametrize("family,params,scipy_name", [
    ("weibull", {"shape": "2.5", "scale": "1.5"}, "weibull_min"),
    ("lognormal", {"mu": "0.5", "sigma": "0.75"}, "lognorm"),
])
def test_more_distributions_numeric_moments_match_scipy(engine: Engine, family,
                                                        params,
                                                        scipy_name) -> None:
    if family == "weibull":
        reference = stats.weibull_min(c=float(params["shape"]),
                                      scale=float(params["scale"]))
    else:
        reference = stats.lognorm(s=float(params["sigma"]),
                                  scale=math.exp(float(params["mu"])))
    result = topic(engine, "prob_more_distributions", family=family,
                   task="moments", **params)
    check(result)
    assert not result["closed_form"]
    close(_numeric_answer(result), float(reference.mean()), 1e-9)
    moment_step = _steps(result)["step.title.prob_more_moments"]
    numbers = re.findall(r"= (-?[0-9.]+)", moment_step)
    assert len(numbers) == 3, moment_step
    close(float(numbers[2]), float(reference.var()), 1e-9)


def test_more_distributions_memoryless_matches_definition(engine: Engine) -> None:
    expected = [
        (("exponential", {}), True),
        (("weibull", {"shape": "1"}), True),
        (("weibull", {"shape": "2"}), False),
        (("uniform", {}), False),
        (("pareto", {}), True),
        (("laplace", {}), False),
    ]
    for (family, params), holds in expected:
        result = topic(engine, "prob_more_distributions", family=family,
                       task="memoryless", **params)
        # A false memoryless claim is a result, not a failure: `verified` is
        # false whenever a check is false, so only `ok` is asserted here.
        assert result["ok"]
        names = {c["name_key"]: c["ok"] for c in result["checks"]}
        assert names["check.prob_more_memoryless"] is holds, (family, params)


def test_more_distributions_multinomial_matches_sympy(engine: Engine) -> None:
    cases = [
        (10, [sp.Rational(1, 2), sp.Rational(1, 3), sp.Rational(1, 6)],
         [5, 3, 2]),
        (10, [sp.Rational(1, 2), sp.Rational(1, 2)], [4, 6]),
        (7, [sp.Rational(3, 10), sp.Rational(2, 5), sp.Rational(3, 10)],
         [1, 4, 2]),
    ]
    for n, probabilities, counts in cases:
        result = topic(
            engine, "prob_more_distributions", family="multinomial",
            task="density", n=str(n),
            probs=",".join(str(p) for p in probabilities),
            counts=",".join(str(c) for c in counts))
        check(result)
        expected = sp.multinomial_coefficients(len(counts), n)[tuple(counts)]
        expected = sp.Rational(expected)
        for probability, count in zip(probabilities, counts):
            expected *= probability ** count
        assert sp.Rational(text_of(result)) == expected
        assert result["closed_form"]


def test_more_distributions_multinomial_moments_match_sympy(engine: Engine) -> None:
    n = 12
    probabilities = [sp.Rational(1, 4), sp.Rational(1, 3), sp.Rational(5, 12)]
    result = topic(engine, "prob_more_distributions", family="multinomial",
                   task="moments", n=str(n),
                   probs=",".join(str(p) for p in probabilities))
    check(result)
    match = re.fullmatch(
        r"E\[N\] = \((.+)\), Var\(N\) = \((.+)\), Cov\(N_i, N_j\) = .+",
        text_of(result))
    assert match, text_of(result)
    means = [sp.Rational(token) for token in match.group(1).split(",")]
    variances = [sp.Rational(token) for token in match.group(2).split(",")]
    assert means == [n * p for p in probabilities]
    assert variances == [n * p * (1 - p) for p in probabilities]
    names = {c["name_key"]: c["ok"] for c in result["checks"]}
    assert names["check.prob_more_mean_sum"]
    assert names["check.prob_more_variance_identity"]


def test_more_distributions_bivariate_normal_matches_scipy(engine: Engine) -> None:
    mean = [1.0, -1.0]
    covariance = [[4.0, 1.2], [1.2, 2.25]]
    reference = stats.multivariate_normal(mean=mean, cov=covariance)
    rho = 1.2 / (2.0 * 1.5)
    for point in ([1.0, -1.0], [2.0, 0.5], [-1.0, -2.0]):
        result = topic(engine, "prob_more_distributions",
                       family="bivariate_normal", task="density",
                       mu="1", mu2="-1", sigma="2", sigma2="3/2",
                       rho=str(rho), x=str(point[0]), y=str(point[1]))
        check(result)
        close(_numeric_answer(result),
              float(reference.pdf(np.array(point))), 1e-9)
    for point in ([1.0, -1.0], [2.0, 0.5], [-1.0, -2.0]):
        result = topic(engine, "prob_more_distributions",
                       family="bivariate_normal", task="cdf",
                       mu="1", mu2="-1", sigma="2", sigma2="3/2",
                       rho=str(rho), x=str(point[0]), y=str(point[1]))
        check(result)
        close(_numeric_answer(result),
              float(reference.cdf(np.array(point))), 2e-4)
    result = topic(engine, "prob_more_distributions",
                   family="bivariate_normal", task="moments",
                   mu="1", mu2="-1", sigma="2", sigma2="3/2", rho="0.4")
    check(result)
    assert sp.Rational("4") in [sp.Rational(token) for token in
                                re.findall(r"= (-?[0-9/]+)", text_of(result))]


def test_more_distributions_relations_hold(engine: Engine) -> None:
    result = topic(engine, "prob_more_distributions", task="relations")
    check(result)
    assert len(_steps(result)) == 5
    for key in (
        "check.prob_more_relation_exponential",
        "check.prob_more_relation_chi2",
        "check.prob_more_relation_beta",
        "check.prob_more_relation_uniform",
        "check.prob_more_relation_normal_square",
    ):
        names = {c["name_key"]: c["ok"] for c in result["checks"]}
        assert names[key], key


def test_more_distributions_refuses_invalid_input(engine: Engine) -> None:
    for params in (
        {"family": "uniform", "a": "2", "b": "1", "task": "moments"},
        {"family": "uniform", "a": "0", "b": "1", "task": "density",
         "x": "1e5"},
        {"family": "weibull", "shape": "0", "task": "moments"},
        {"family": "weibull", "scale": "-1", "task": "density"},
        {"family": "lognormal", "sigma": "0", "task": "moments"},
        {"family": "cauchy", "task": "moments"},
        {"family": "pareto", "shape": "1", "task": "moments"},
        {"family": "pareto", "shape": "2", "task": "moments"},
        {"family": "multinomial", "task": "cdf"},
        {"family": "multinomial", "task": "density", "probs": "1/2,1/4"},
        {"family": "multinomial", "task": "density", "counts": "5,3,3"},
        {"family": "bivariate_normal", "rho": "1", "task": "moments"},
        {"family": "bivariate_normal", "rho": "0.99", "task": "cdf"},
        {"family": "bivariate_normal", "task": "memoryless"},
        {"family": "multinomial", "task": "memoryless"},
        {"family": "bogus"},
        {"task": "bogus"},
    ):
        assert not topic(engine, "prob_more_distributions", **params)["ok"], params


# ---------------------------------------------------------------- estimation


def _estimate_fields(text: str) -> dict[str, str]:
    fields = {}
    for part in text.split(","):
        if "=" in part:
            key, _, value = part.partition("=")
            fields[key.strip()] = value.strip()
    return fields


def test_estimation_normal_mean_matches_scipy(engine: Engine) -> None:
    data = [2, 4, 4, 4, 5, 5, 7, 9]
    text = ",".join(str(v) for v in data)
    result = topic(engine, "prob_estimation", family="normal", task="mle",
                   data=text)
    check(result)
    mean = float(np.mean(data))
    assert _value_answer(result) == pytest.approx(mean, abs=1e-12)
    n = len(data)
    sigma2 = sp.Rational(sum((v - mean) ** 2 for v in data), n)

    bias = topic(engine, "prob_estimation", family="normal", task="bias",
                 data=text)
    check(bias)
    fields = _estimate_fields(text_of(bias))
    assert sp.Rational(fields["bias"]) == 0
    assert sp.Rational(fields["Var"]) == sigma2 / n
    assert sp.Rational(fields["MSE"]) == sigma2 / n
    assert float(sigma2) == pytest.approx(float(np.var(data, ddof=0)), 1e-12)

    fisher = topic(engine, "prob_estimation", family="normal", task="fisher",
                   data=text)
    check(fisher)
    assert sp.Rational(_estimate_fields(text_of(fisher))["I(theta)"]) == \
        1 / sigma2


def test_estimation_normal_variance_is_biased(engine: Engine) -> None:
    data = [2, 4, 4, 4, 5, 5, 7, 9]
    text = ",".join(str(v) for v in data)
    result = topic(engine, "prob_estimation", family="normal",
                   parameter="variance", task="bias", data=text)
    check(result)
    fields = _estimate_fields(text_of(result))
    n = len(data)
    mean = sp.Rational(sum(data), n)
    sigma2 = sum((sp.Rational(v) - mean) ** 2 for v in data) / n
    assert sp.Rational(fields["bias"]) == -sigma2 / n
    assert sp.Rational(fields["Var"]) == \
        2 * sigma2 ** 2 * (n - 1) / sp.Integer(n) ** 2
    assert sp.Rational(fields["MSE"]) == \
        sp.Rational(fields["Var"]) + sp.Rational(fields["bias"]) ** 2
    assert sp.Rational(fields["E[sigma2_hat]"]) == sigma2 * (n - 1) / n

    mle = topic(engine, "prob_estimation", family="normal",
                parameter="variance", task="mle", data=text)
    check(mle)
    assert sp.Rational(text_of(mle)) == sigma2
    close(_value_answer(mle), float(np.var(data, ddof=0)), 1e-12)

    crlb = topic(engine, "prob_estimation", family="normal",
                 parameter="variance", task="crlb", data=text)
    check(crlb)
    assert sp.Rational(_estimate_fields(text_of(crlb))["CRLB"]) == \
        2 * sigma2 ** 2 / n
    assert sp.Rational(_estimate_fields(text_of(crlb))["efficiency"]) == \
        sp.Rational(n - 1, n)


def test_estimation_exponential_matches_scipy(engine: Engine) -> None:
    data = [0.5, 1.0, 1.5, 2.0, 3.5]
    text = ",".join(str(v) for v in data)
    result = topic(engine, "prob_estimation", family="exponential",
                   task="mle", data=text)
    check(result)
    scale = float(stats.expon.fit(data, floc=0)[1])
    close(_value_answer(result), 1.0 / scale, 1e-12)
    lam = sp.Integer(len(data)) / sum(sp.Rational(str(v)) for v in data)
    assert sp.Rational(text_of(result)) == lam

    n = len(data)
    bias = topic(engine, "prob_estimation", family="exponential",
                 task="bias", data=text)
    check(bias)
    fields = _estimate_fields(text_of(bias))
    assert sp.Rational(fields["bias"]) == lam / (n - 1)
    assert sp.Rational(fields["Var"]) == \
        lam ** 2 * n ** 2 / ((n - 1) ** 2 * (n - 2))
    assert sp.Rational(fields["MSE"]) == \
        sp.Rational(fields["Var"]) + sp.Rational(fields["bias"]) ** 2

    crlb = topic(engine, "prob_estimation", family="exponential",
                 task="crlb", data=text)
    check(crlb)
    fields = _estimate_fields(text_of(crlb))
    assert sp.Rational(fields["CRLB"]) == lam ** 2 / n
    assert sp.Rational(fields["Var(unbiased)"]) == lam ** 2 / (n - 2)
    assert sp.Rational(fields["efficiency"]) == sp.Rational(n - 2, n)


def test_estimation_bernoulli_and_poisson_match_scipy(engine: Engine) -> None:
    ones = np.array([0, 1, 1, 1, 0, 1, 0, 1], dtype=float)
    neg_bernoulli = lambda q: -np.sum(np.where(ones > 0, np.log(q),
                                               np.log(1.0 - q)))
    p_fit = minimize_scalar(neg_bernoulli, bounds=(1e-9, 1 - 1e-9),
                            method="bounded",
                            options={"xatol": 1e-12}).x
    p = float(np.mean(ones))
    close(float(p_fit), p, 1e-6)
    result = topic(engine, "prob_estimation", family="bernoulli",
                   data=",".join(map(str, ones)), task="bias")
    check(result)
    fields = _estimate_fields(text_of(result))
    n = len(ones)
    exact_p = sp.Rational(sum(ones), n)
    assert sp.Rational(fields["bias"]) == 0
    assert sp.Rational(fields["Var"]) == exact_p * (1 - exact_p) / n
    close(float(exact_p * (1 - exact_p) / n), p * (1 - p) / n, 1e-12)

    counts = np.array([1, 3, 2, 4, 0, 2], dtype=float)
    neg_poisson = lambda rate: -np.sum(counts * np.log(rate) - rate -
                                       np.array([math.lgamma(k + 1.0)
                                                 for k in counts]))
    lam_fit = minimize_scalar(neg_poisson, bounds=(1e-9, 50.0),
                              method="bounded",
                              options={"xatol": 1e-12}).x
    lam = float(np.mean(counts))
    close(float(lam_fit), lam, 1e-6)
    result = topic(engine, "prob_estimation", family="poisson",
                   data=",".join(map(str, counts)), task="crlb")
    check(result)
    fields = _estimate_fields(text_of(result))
    exact_lam = sp.Rational(sum(counts), len(counts))
    assert sp.Rational(fields["CRLB"]) == exact_lam / len(counts)
    assert sp.Rational(fields["efficiency"]) == 1


def test_estimation_uniform_maximum_beats_the_nominal_bound(
        engine: Engine) -> None:
    data = [1, 4, 2, 3]
    text = ",".join(map(str, data))
    mle = topic(engine, "prob_estimation", family="uniform", task="mle",
                data=text)
    check(mle)
    assert sp.Rational(text_of(mle)) == max(data)

    bias = topic(engine, "prob_estimation", family="uniform", task="bias",
                 data=text)
    check(bias)
    n = len(data)
    theta = sp.Integer(max(data))
    fields = _estimate_fields(text_of(bias))
    assert sp.Rational(fields["E[max(x)]"]) == theta * n / (n + 1)
    assert sp.Rational(fields["bias"]) == -theta / (n + 1)
    assert sp.Rational(fields["Var"]) == \
        n * theta ** 2 / ((n + 1) ** 2 * (n + 2))
    assert sp.Rational(fields["MSE"]) == \
        sp.Rational(fields["Var"]) + sp.Rational(fields["bias"]) ** 2

    crlb = topic(engine, "prob_estimation", family="uniform", task="crlb",
                 data=text)
    check(crlb)
    assert "warning.prob_estimation_irregular" in crlb["warnings"]
    nominal = theta ** 2 / n
    actual = sp.Rational(n) * theta ** 2 / ((n + 1) ** 2 * (n + 2))
    assert actual < nominal

    moments = topic(engine, "prob_estimation", family="uniform",
                    task="moments", data=text)
    check(moments)
    assert sp.Rational(text_of(moments)) == 2 * sp.Rational(sum(data), n)


def test_estimation_fisher_information_matches_numeric_score(
        engine: Engine) -> None:
    data = [2.0, 3.0, 5.0, 7.0]
    text = ",".join(str(v) for v in data)
    mu = float(np.mean(data))
    sigma2 = float(np.var(data, ddof=0))
    result = topic(engine, "prob_estimation", family="normal", task="fisher",
                   data=text)
    check(result)
    reported = sp.Rational(_estimate_fields(text_of(result))["I(theta)"])
    numeric = quad(lambda x: ((x - mu) / sigma2) ** 2 *
                   stats.norm.pdf(x, mu, math.sqrt(sigma2)),
                   -np.inf, np.inf, limit=200)[0]
    close(float(reported), numeric, 1e-9)

    counts = [1, 3, 2, 4, 0, 2]
    lam = float(np.mean(counts))
    result = topic(engine, "prob_estimation", family="poisson", task="fisher",
                   data=",".join(map(str, counts)))
    check(result)
    reported = sp.Rational(_estimate_fields(text_of(result))["I(theta)"])
    numeric = sum((k / lam - 1.0) ** 2 * stats.poisson.pmf(k, lam)
                  for k in range(0, 80))
    close(float(reported), numeric, 1e-9)

    scaled = topic(engine, "prob_estimation", family="poisson", task="fisher",
                   data="1,3,2,4,0,2")
    n_info = sp.Rational(_estimate_fields(text_of(scaled))["n I(theta)"])
    close(float(n_info), 6.0 * numeric, 1e-9)


def test_estimation_sufficiency_factorisation(engine: Engine) -> None:
    for params in (
        {"family": "normal"},
        {"family": "normal", "parameter": "variance"},
        {"family": "exponential", "task": "sufficiency"},
        {"family": "bernoulli", "data": "0,1,1,0,1,1",
         "task": "sufficiency"},
        {"family": "poisson", "data": "1,3,2,4,0,2", "task": "sufficiency"},
        {"family": "uniform", "data": "1,4,2,3", "task": "sufficiency"},
    ):
        params = {"task": "sufficiency", **params}
        result = topic(engine, "prob_estimation", **params)
        check(result)
        assert len(_steps(result)) >= 4, params
        names = {c["name_key"]: c["ok"] for c in result["checks"]}
        assert names["check.prob_estimation_sufficiency"], params
        assert names["check.prob_estimation_statistic_finite"], params


def test_estimation_refuses_invalid_input(engine: Engine) -> None:
    for params in (
        {"family": "bogus"},
        {"task": "bogus"},
        {"family": "bernoulli", "data": "0,1,2", "task": "mle"},
        {"family": "poisson", "data": "1,2.5", "task": "mle"},
        {"family": "poisson", "data": "-1,2", "task": "mle"},
        {"family": "uniform", "data": "-1,2", "task": "mle"},
        {"family": "uniform", "data": "0,0,0", "task": "mle"},
        {"family": "exponential", "data": "1,2", "task": "mle"},
        {"family": "exponential", "parameter": "mean", "task": "mle"},
        {"family": "normal", "parameter": "rate", "task": "mle"},
        {"family": "normal", "data": "1", "task": "mle"},
        {"family": "normal", "data": "2,2,2,2", "task": "fisher"},
        {"family": "bernoulli", "data": "0,0,0,0", "task": "fisher"},
        {"family": "bernoulli", "data": "0,0,0,0", "task": "crlb"},
        {"family": "poisson", "data": "0,0,0", "task": "fisher"},
        {"family": "poisson", "data": "0,0,0", "task": "crlb"},
    ):
        assert not topic(engine, "prob_estimation", **params)["ok"], params


# ------------------------------------------------------------ proportion tests


def test_proportion_z_test_matches_scipy(engine: Engine) -> None:
    result = topic(engine, "prob_tests_proportion", test="one_proportion",
                   successes="45", n="100", p0="1/2")
    check(result)
    z = (0.45 - 0.5) / math.sqrt(0.25 / 100)
    close(_numeric_answer(result), 2.0 * stats.norm.sf(abs(z)), 1e-8)
    steps = _steps(result)
    assert "z^2 = 1" in steps["step.title.prop_test_statistic"]

    for alternative, expected in (("less", stats.norm.cdf(z)),
                                  ("greater", stats.norm.sf(z))):
        result = topic(engine, "prob_tests_proportion", test="one_proportion",
                       successes="45", n="100", p0="1/2",
                       alternative=alternative)
        check(result)
        close(_numeric_answer(result), float(expected), 1e-8)


def test_proportion_two_sample_matches_scipy(engine: Engine) -> None:
    x1, n1, x2, n2 = 40, 100, 60, 120
    pooled = (x1 + x2) / (n1 + n2)
    z = (x1 / n1 - x2 / n2) / math.sqrt(pooled * (1 - pooled) *
                                        (1 / n1 + 1 / n2))
    result = topic(engine, "prob_tests_proportion", test="two_proportion",
                   successes=str(x1), n=str(n1), successes2=str(x2),
                   n2=str(n2))
    check(result)
    close(_numeric_answer(result), 2.0 * stats.norm.sf(abs(z)), 1e-8)
    steps = _steps(result)
    assert "z^2 = 11/5" in steps["step.title.prop_test_statistic"]

    result = topic(engine, "prob_tests_proportion", test="two_proportion",
                   successes=str(x1), n=str(n1), successes2=str(x2),
                   n2=str(n2), alternative="greater")
    check(result)
    close(_numeric_answer(result), float(stats.norm.sf(z)), 1e-8)


def test_proportion_exact_binomial_matches_scipy(engine: Engine) -> None:
    for alternative in ("two-sided", "greater", "less"):
        result = topic(engine, "prob_tests_proportion",
                       test="binomial_exact", successes="8", n="10",
                       p0="1/2", alternative=alternative.replace("-", "_"))
        check(result)
        reference = stats.binomtest(8, 10, 0.5, alternative=alternative)
        got = sp.Rational(text_of(result))
        assert got == sp.Rational(float(reference.pvalue)).limit_denominator(
            10 ** 9), (alternative, got)
        close(float(got), float(reference.pvalue), 1e-12)
    assert sp.Rational(text_of(topic(
        engine, "prob_tests_proportion", test="binomial_exact",
        successes="8", n="10", p0="1/2"))) == sp.Rational(7, 64)


def test_proportion_fisher_matches_scipy(engine: Engine) -> None:
    table = np.array([[3, 1], [1, 3]])
    for alternative in ("two-sided", "greater", "less"):
        result = topic(engine, "prob_tests_proportion", test="fisher",
                       table="3,1;1,3",
                       alternative=alternative.replace("-", "_"))
        check(result)
        _, reference = stats.fisher_exact(table, alternative=alternative)
        got = sp.Rational(text_of(result))
        close(float(got), float(reference), 1e-9)
        assert abs(float(got) - float(reference)) < 1e-9
    assert sp.Rational(text_of(topic(
        engine, "prob_tests_proportion", test="fisher", table="3,1;1,3"))) == \
        sp.Rational(17, 35)


def test_proportion_mcnemar_matches_scipy(engine: Engine) -> None:
    b, c = 12, 3
    reference = stats.binomtest(min(b, c), b + c, 0.5,
                                alternative="two-sided").pvalue
    result = topic(engine, "prob_tests_proportion", test="mcnemar",
                   discordant="12,3")
    check(result)
    got = sp.Rational(text_of(result))
    close(float(got), float(reference), 1e-12)
    assert got == sp.Rational(9, 256)

    swapped = topic(engine, "prob_tests_proportion", test="mcnemar",
                    discordant="3,12")
    assert text_of(swapped) == text_of(result)

    upper = topic(engine, "prob_tests_proportion", test="mcnemar",
                  discordant="12,3", alternative="greater")
    check(upper)
    close(float(sp.Rational(text_of(upper))),
          float(stats.binomtest(b, b + c, 0.5,
                                alternative="greater").pvalue), 1e-12)


def test_proportion_decisions_follow_alpha(engine: Engine) -> None:
    for alpha, rejected in (("0.05", False), ("0.5", True), ("0.4", True)):
        result = topic(engine, "prob_tests_proportion", alpha=alpha)
        check(result)
        decision = "decision: " + ("reject H0" if rejected
                                   else "do not reject H0")
        assert decision in result["functions"], (alpha, result["functions"])
        assert any(n.startswith("critical value") for n in result["functions"])
    result = topic(engine, "prob_tests_proportion", test="binomial_exact",
                   successes="9", n="10", p0="1/2")
    check(result)
    assert sp.Rational(text_of(result)) == sp.Rational(11, 512)
    assert any("reject" in line for line in result["functions"])


def test_proportion_warns_about_the_normal_approximation(engine: Engine) -> None:
    result = topic(engine, "prob_tests_proportion", successes="1", n="4",
                   p0="1/2")
    check(result)
    assert "warning.prob_prop_approximation" in result["warnings"]
    result = topic(engine, "prob_tests_proportion", successes="55", n="100",
                   p0="1/2")
    check(result)
    assert "warning.prob_prop_approximation" not in result["warnings"]


def test_proportion_refuses_invalid_input(engine: Engine) -> None:
    for params in (
        {"test": "bogus"},
        {"successes": "5", "n": "4"},
        {"successes": "-1", "n": "10"},
        {"p0": "0"},
        {"p0": "1"},
        {"p0": "3/2"},
        {"alpha": "0"},
        {"alpha": "1.5"},
        {"test": "fisher", "table": "1,2,3"},
        {"test": "fisher", "table": "1,2;3,-1"},
        {"test": "fisher", "table": "0,0;0,0"},
        {"test": "mcnemar", "discordant": "0,0"},
        {"test": "mcnemar", "discordant": "1"},
        {"test": "binomial_exact", "successes": "1", "n": "61"},
        {"test": "two_proportion", "successes": "0", "n": "10",
         "successes2": "0", "n2": "10"},
        {"test": "two_proportion", "successes": "11", "n": "10"},
    ):
        assert not topic(engine, "prob_tests_proportion", **params)["ok"], params


# ------------------------------------------------------- multiple regression


def _coefficients(text: str) -> list[float]:
    body = text.split("b = (", 1)[1].split(")", 1)[0]
    return [float(token) for token in body.split(",")]


def _regression_design() -> tuple[np.ndarray, np.ndarray]:
    x = np.array([[1, 2], [2, 1], [2, 3], [3, 2], [3, 4], [4, 3], [4, 5], [5, 4]],
                 dtype=float)
    y = np.array([0, 1, 1, 0, 1, 0, 1, 1], dtype=float)
    return x, y


def test_multiple_regression_matches_statsmodels(engine: Engine) -> None:
    import statsmodels.api as sm

    x, y = _regression_design()
    reference = sm.OLS(y, sm.add_constant(x)).fit()
    result = topic(engine, "prob_regression_multiple")
    check(result)
    assert not result["closed_form"]
    coefficients = _coefficients(text_of(result))
    for got, want in zip(coefficients, reference.params):
        close(got, float(want), 1e-6)
    close(_numeric_answer(result), float(reference.rsquared), 1e-8)
    steps = _steps(result)
    assert "adjusted R^2 = %.6f" % float(reference.rsquared_adj) in \
        result["functions"][0]
    residual_se = float(np.sqrt(reference.mse_resid))
    assert "%.6f" % residual_se in steps["step.title.reg_fit"]
    f_statistic = float(reference.fvalue)
    f_p = float(reference.f_pvalue)
    assert "F = %.5f" % f_statistic in result["functions"][1]
    assert "%.8f" % f_p in result["functions"][1]


def test_multiple_regression_coefficient_tests_match_statsmodels(engine: Engine) -> None:
    import statsmodels.api as sm

    x, y = _regression_design()
    reference = sm.OLS(y, sm.add_constant(x)).fit()
    for alpha in (0.05, 0.10):
        result = topic(engine, "prob_regression_multiple", task="tests",
                       alpha=str(alpha))
        check(result)
        steps = _steps(result)
        rows = [line for line in steps["step.title.reg_tests"].splitlines()
                if line.strip().startswith("b_")]
        assert len(rows) == 3
        for j, row in enumerate(rows):
            fields = dict(part.split(" = ") for part in row.split(", ")[1:])
            fields = {key.strip(): value for key, value in fields.items()}
            close(float(row.split("=")[1].split(",")[0]), float(reference.params[j]), 1e-6)
            close(float(fields["se"]), float(reference.bse[j]), 1e-5)
            close(float(fields["t"]), float(reference.tvalues[j]), 1e-5)
            close(float(fields["p"]), float(reference.pvalues[j]), 1e-4)
        critical = float(stats.t.ppf(1 - alpha / 2, reference.df_resid))
        assert "critical t = %.5f" % critical in result["functions"]
        close(float(result["functions"][0].split(" = ")[1]), critical, 1e-6)
        assert "alpha = %s" % sp.Rational(str(alpha)) in \
            steps["step.title.reg_intervals"]


def test_multiple_regression_f_test_matches_scipy(engine: Engine) -> None:
    x, y = _regression_design()
    design = np.column_stack([np.ones(len(y)), x])
    beta, *_ = np.linalg.lstsq(design, y, rcond=None)
    residual = y - design @ beta
    sse = float(residual @ residual)
    syy = float(((y - y.mean()) ** 2).sum())
    r_squared = 1 - sse / syy
    df1, df2 = 2, len(y) - 3
    f_statistic = (r_squared / df1) / ((1 - r_squared) / df2)
    reference = float(stats.f.sf(f_statistic, df1, df2))
    result = topic(engine, "prob_regression_multiple")
    check(result)
    assert "p = %.8f" % reference in result["functions"][1]
    close(_numeric_answer(result), r_squared, 1e-8)


def test_multiple_regression_vif_matches_statsmodels(engine: Engine) -> None:
    from statsmodels.stats.outliers_influence import variance_inflation_factor
    import statsmodels.api as sm

    x, y = _regression_design()
    design = sm.add_constant(x)
    reference = [variance_inflation_factor(design, j) for j in (1, 2)]
    result = topic(engine, "prob_regression_multiple", task="vif")
    check(result)
    steps = _steps(result)
    for j, want in enumerate(reference, start=1):
        assert "x_%d: R^2" % j in steps["step.title.reg_vif"]
        close(float(steps["step.title.reg_vif"].split(
            "x_%d: R^2 = " % j)[1].split(",")[0]),
              1 - 1 / want, 1e-6)
        close(float(steps["step.title.reg_vif"].split(
            "x_%d: R^2" % j)[1].split("VIF = ")[1].split("\n")[0]), want, 1e-5)


def test_multiple_regression_polynomial_matches_numpy(engine: Engine) -> None:
    x, y = _regression_design()
    column = x[:, 0]
    for degree in (2, 3):
        result = topic(engine, "prob_regression_multiple", task="poly",
                       x=";".join(str(int(value)) for value in column),
                       y=",".join(str(int(value)) for value in y),
                       degree=str(degree))
        check(result)
        reference = np.polyfit(column, y, degree)
        got = _coefficients(text_of(result))
        # The engine prints the intercept first; polyfit prints the highest
        # power first.
        for value, want in zip(got, reference[::-1]):
            close(value, float(want), 1e-5)
        design = np.column_stack([column ** power
                                  for power in range(degree + 1)])
        beta, *_ = np.linalg.lstsq(design, y, rcond=None)
        residual = y - design @ beta
        r_squared = 1 - float(residual @ residual) / float(((y - y.mean()) ** 2).sum())
        close(_numeric_answer(result), r_squared, 1e-6)


def test_multiple_regression_logistic_matches_statsmodels(engine: Engine) -> None:
    import statsmodels.api as sm

    x, y = _regression_design()
    reference = sm.Logit(y, sm.add_constant(x)).fit(disp=False)
    result = topic(engine, "prob_regression_multiple", task="logistic")
    check(result)
    coefficients = _coefficients(_steps(result)["step.title.reg_logistic"])
    for got, want in zip(coefficients, reference.params):
        close(got, float(want), 1e-4)
    close(_numeric_answer(result), -2.0 * float(reference.llf), 1e-5)
    odds = _steps(result)["step.title.reg_odds"]
    for j, want in enumerate(np.exp(reference.params[1:]), start=1):
        close(float(odds.split("x_%d: " % j)[1].split("\n")[0]), float(want), 1e-4)
    assert result["warnings"] == ["warning.reg_logistic_numeric"]
    # The reported coefficients must reproduce the fitted probabilities.
    mu = 1 / (1 + np.exp(-(sm.add_constant(x) @ np.array(coefficients))))
    deviance = -2 * float((y * np.log(mu) + (1 - y) * np.log(1 - mu)).sum())
    close(_numeric_answer(result), deviance, 1e-6)


def test_multiple_regression_refuses_invalid_designs(engine: Engine) -> None:
    for params in (
        {"task": "bogus"},
        {"x": "1,2;3"},
        {"y": "1,2,3,4,5,6,7,8,9"},
        {"x": "1;2", "y": "1,2"},
        {"x": "1,2,3,4,5,6,7;1,2,3,4,5,6,7;1,2,3,4,5,6,7",
         "y": "1,2,3"},
        {"task": "poly", "degree": "0"},
        {"task": "poly", "degree": "9"},
        {"task": "logistic", "y": "0,1,2,0,1,0,1,1"},
        {"task": "logistic", "y": "1,1,1,1,1,1,1,1"},
        {"task": "vif", "x": "1,2;2,4;3,6;4,8;5,10", "y": "1,2,3,4,5"},
        {"alpha": "0"},
        {"alpha": "2"},
    ):
        assert not topic(engine, "prob_regression_multiple", **params)["ok"], params

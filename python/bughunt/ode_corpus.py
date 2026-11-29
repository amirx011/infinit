"""Labeled ODE corpus for the classification audit.

Every case carries the type and method the reader is supposed to choose. The
corpus is generated from the construction of each equation (roots, forcing
kind), so the label is known by construction rather than guessed from the
output. Cases that the classifier legitimately routes to an earlier family
(for example a Bernoulli equation that is also separable) are written so only
one classification applies.

Run `python3 python/bughunt/classify_ode.py` to measure.
"""

from __future__ import annotations

import sympy as sp

from harness import Case

X = sp.Symbol("x")


def _poly(poly: sp.Expr) -> str:
    """Characteristic polynomial as the project parser wants it."""
    text = str(sp.expand(poly))
    return text.replace("**", "^").replace("*", "")


def _derivs(order: int) -> str:
    return "y''" if order == 2 else "y" + "'" * order


def _linear_homogeneous(roots: list[complex]) -> str:
    """y^(n) + a_{n-1} y^(n-1) + ... + a0 y = 0 from its roots."""
    r = sp.Symbol("r")
    poly = sp.expand(sp.prod([r - sp.nsimplify(root) for root in roots]))
    coeffs = sp.Poly(poly, r).all_coeffs()
    n = len(roots)
    terms = []
    for i, coeff in enumerate(coeffs):
        power = n - i
        c = sp.nsimplify(coeff)
        if c == 0:
            continue
        if power == 0:
            body = "y"
        elif power == 1:
            body = "y'"
        else:
            body = "y" + "'" * power
        if c == 1:
            terms.append(body)
        elif c == -1:
            terms.append("-" + body)
        else:
            terms.append(f"{c}{body}")
    return " + ".join(terms).replace("+ -", "- ") + " = 0"


def _uc(roots: list[complex], rhs: str) -> str:
    eq = _linear_homogeneous(roots)
    return eq.replace(" = 0", f" = {rhs}")


def corpus() -> list[Case]:
    cases: list[Case] = []

    def add(name: str, text: str, type_id, method, family: str):
        cases.append(
            Case(
                name=name,
                module="ode",
                request={"input": text},
                expect={"ok": True, "type_id": type_id, "method": method},
                family=family,
            )
        )

    # ---------------------------------------------------------- first order
    for a in (1, 2, -1):
        for k in (0, 1, 2):
            for m in (1, 2, 3):
                add(
                    f"sep-{a}-{k}-{m}",
                    f"y' = {a}x^{k} y^{m}",
                    "separable",
                    "separable",
                    "separable",
                )
    for a in (3, -2):
        for k in (0, 1, 3):
            for m in (1, 2):
                add(
                    f"sep2-{a}-{k}-{m}",
                    f"y' = {a}x^{k} y^{m}",
                    "separable",
                    "separable",
                    "separable",
                )
    for a in (1, 2, -3):
        for b in (1, 2, -1):
            add(
                f"lin-{a}-{b}",
                f"y' + {a}y = {b}x^2",
                "linear",
                "integrating_factor",
                "linear_first_order",
            )
            # x y' + a y = b x^3 is also exact as written; both methods are
            # correct and the reader documents exact-before-linear.
            add(
                f"lin-x-{a}-{b}",
                f"x y' + {a}y = {b}x^3",
                ("linear", "exact"),
                ("integrating_factor", "exact"),
                "linear_first_order",
            )
    add("lin-exp", "y' - 2y = e^x", "linear", "integrating_factor",
        "linear_first_order")
    for rhs in ("e^x", "sin(x)", "x^2 + 1", "cos(2x)"):
        add(f"lin-rhs-{rhs}", f"y' + 2y = {rhs}", "linear",
            "integrating_factor", "linear_first_order")
    add("lin-swapped", "e^x = y' + y", "linear", "integrating_factor",
        "linear_first_order")
    add("lin-spaces", "y'  +  3 y  =  sin(x)", "linear", "integrating_factor",
        "linear_first_order")

    for a in (1, 2):
        for b in (1, 2, -1):
            add(
                f"bernoulli-{a}-{b}",
                f"y' + {a}y = {b}x y^2",
                "bernoulli",
                "bernoulli",
                "bernoulli",
            )
            add(
                f"bernoulli3-{a}-{b}",
                f"y' + {a}y = {b}x^2 y^3",
                "bernoulli",
                "bernoulli",
                "bernoulli",
            )

    for a in (1, 2, -1):
        add(
            f"homog-{a}",
            f"y' = (x^2 + {a}y^2)/(x y)",
            ("homogeneous", "bernoulli"),
            ("homogeneous_substitution", "bernoulli"),
            "homogeneous_first_order",
        )
    add("homog-shift", "y' = (x + y)/(x - y)", "homogeneous",
        "homogeneous_substitution", "homogeneous_first_order")

    for a in (1, 2):
        add(
            f"exact-{a}",
            f"({a}x + y) + (x + {a}y) y' = 0",
            "exact",
            "exact",
            "exact_first_order",
        )
    add("exact-poly", "(2x + 3y) + (3x + 4y) y' = 0", "exact", "exact",
        "exact_first_order")
    add("exact-trig", "(2x + cos(y)) + (-x sin(y) + 2y) y' = 0", "exact",
        "exact", "exact_first_order")

    add("clairaut", "y = x y' + y'^2", "clairaut", "clairaut", "clairaut")
    add("clairaut-sin", "y = x y' + sin(y')", "clairaut", "clairaut",
        "clairaut")

    # ------------------------------------------------- constant coefficients
    root_sets = [
        [1, 2],
        [1, 1],
        [0, 3],
        [-1, -2],
        [2, -2],
        [sp.Rational(1, 2), 3],
    ]
    for roots in root_sets:
        label = "-".join(str(r) for r in roots)
        add(
            f"cc-hom-{label}",
            _linear_homogeneous(list(roots)),
            "linear_cc",
            "characteristic_equation",
            "cc_homogeneous",
        )
        add(
            f"cc-complex-{label}",
            _linear_homogeneous([sp.I, -sp.I] + list(roots)),
            "linear_cc",
            "characteristic_equation",
            "cc_homogeneous",
        )
    for roots in ([1, 1, 2], [0, 0, 1], [1, 2, 3], [-1, 0, 1],
                  [sp.I, -sp.I, 1]):
        label = "-".join(str(r) for r in roots)
        add(
            f"cc-hom3-{label}",
            _linear_homogeneous(list(roots)),
            "linear_cc",
            "characteristic_equation",
            "cc_homogeneous",
        )
    for roots in ([1, 1, 1, 2], [0, 1, 2, 3], [sp.I, -sp.I, 2, 3],
                  [1, 1, 2, 2], [0, 0, 0, 0]):
        label = "-".join(str(r) for r in roots)
        add(
            f"cc-hom4-{label}",
            _linear_homogeneous(list(roots)),
            "linear_cc",
            "characteristic_equation",
            "cc_homogeneous",
        )
    add("cc-hom5", _linear_homogeneous([1, 1, 2, 3, 4]), "linear_cc",
        "characteristic_equation", "cc_homogeneous")
    add("cc-hom6", _linear_homogeneous([0, 1, 1, 2, 3, 3]), "linear_cc",
        "characteristic_equation", "cc_homogeneous")

    # Undetermined coefficients: polynomial, exponential, trig, products, sums.
    rhs_uc = [
        "1", "x", "x^2", "x^3", "x + 1", "2x^2 - 3",
        "e^x", "e^(2x)", "e^(-x)", "x e^x", "x^2 e^x",
        "sin(x)", "cos(x)", "sin(2x)", "cos(3x)", "x sin(x)",
        "e^x sin(x)", "e^x cos(2x)",
        "x + e^x", "sin(x) + cos(x)", "x^2 + e^x", "e^x sin(x) + x",
    ]
    bases = [[1, 2], [0, 1], [1, 1], [sp.I, -sp.I], [2, 3], [0, 0, 1],
             [1, 1, 2]]
    for roots in bases:
        label = "-".join(str(r) for r in roots)
        for rhs in rhs_uc:
            add(
                f"uc-{label}-{rhs}",
                _uc(list(roots), rhs),
                "linear_cc",
                "undetermined_coefficients",
                "uc",
            )

    for roots in ([2, -2], [0, 2], [1, 3], [sp.Rational(1, 2), 1],
                  [-1, 3]):
        label = "-".join(str(r) for r in roots)
        for rhs in ("x^2 e^x", "e^x cos(x)", "x + sin(x)", "e^(2x) x",
                    "cos(x) + e^x", "x^3 - x"):
            add(
                f"uc2-{label}-{rhs}",
                _uc(list(roots), rhs),
                "linear_cc",
                "undetermined_coefficients",
                "uc",
            )
    for rhs in ("e^x", "x", "sin(x)", "x^2 + e^x"):
        add(
            f"uc-order3-{rhs}",
            _uc([1, 1, 2], rhs),
            "linear_cc",
            "undetermined_coefficients",
            "uc",
        )

    # Variation of parameters: forcings that are not UC-eligible.
    for rhs in ("tan(x)", "sec(x)", "ln(x)", "1/x", "e^x/x",
                "1/cos(x)^2", "1/(1 + x^2)", "x tan(x)"):
        add(
            f"vp-{rhs}",
            _uc([1, -1], rhs),
            "linear_cc",
            "variation_of_parameters",
            "vp",
        )
    add("vp-cc", _uc([sp.I, -sp.I], "tan(x)"), "linear_cc",
        "variation_of_parameters", "vp")
    add("vp-cc2", _uc([2, 3], "sec(x)"), "linear_cc",
        "variation_of_parameters", "vp")
    for rhs in ("tan(2x)", "ln(x) + 1", "sec(x)^2", "1/(x^2 + 1)"):
        add(f"vp2-{rhs}", _uc([1, 2], rhs), "linear_cc",
            "variation_of_parameters", "vp")

    # Missing y, constant coefficients, non-homogeneous: the direct method is
    # the documented default, not reduction of order.
    for a in (1, 2, -1):
        for rhs in ("e^x", "x + 1", "sin(x)", "x^2"):
            add(
                f"missing-y-{a}-{rhs}",
                f"y'' + {a}y' = {rhs}",
                "linear_cc",
                "undetermined_coefficients",
                "missing_y",
            )
    add("missing-y-order3", "y''' + y'' = x + 1", "linear_cc",
        "undetermined_coefficients", "missing_y")
    add("missing-y-vp", "y'' + y' = tan(x)", "linear_cc",
        "variation_of_parameters", "missing_y")

    # Direct integration.
    for rhs in ("sin(x)", "e^x", "x^2", "1/x", "cos(2x)"):
        add(f"direct-{rhs}", f"y'' = {rhs}", "direct_integration",
            "direct_integration", "direct_integration")

    # Missing x: reduction with p = y'.
    for rhs in ("y'^2", "2y'", "y'^2 + 1", "x y'^2"):
        # No bare y either, so the missing-y reduction is equally valid.
        add(f"missing-x-{rhs}", f"y'' = {rhs}",
            ("reduction_missing_x", "reduction_missing_y", "linear_cc"),
            ("reduction_of_order", "characteristic_equation"), "missing_x")

    # Cauchy-Euler, all three root cases and non-homogeneous.
    cauchy = [
        ("x^2 y'' - 2x y' + 2y = 0", [1, 2]),
        ("x^2 y'' + x y' - y = 0", [1, -1]),
        ("x^2 y'' + 3x y' + y = 0", [-1, -1]),
        ("x^2 y'' + 4y = 0", [sp.I * 2, -sp.I * 2]),
        ("x^2 y'' + x y' + y = 0", [sp.I, -sp.I]),
        ("x^3 y''' - 3x^2 y'' + 6x y' - 6y = 0", [1, 2, 3]),
    ]
    for text, _roots in cauchy:
        add(f"cauchy-{len(cases)}", text, "linear_higher", "cauchy_euler",
            "cauchy_euler")
    add("cauchy-nh", "x^2 y'' + x y' - y = x^2", "linear_higher",
        "cauchy_euler", "cauchy_euler")
    add("cauchy-nh2", "x^2 y'' + x y' - y = ln(x)", "linear_higher",
        "cauchy_euler", "cauchy_euler")

    # Notation variants: leading coefficient, fractions, swapped sides, spaces.
    add("uc-leading", "2y'' + 6y' + 4y = 2e^x", "linear_cc",
        "undetermined_coefficients", "notation")
    add("uc-fraction", "y'' + y = 1/2 e^x", "linear_cc",
        "undetermined_coefficients", "notation")
    add("uc-swapped", "e^x = y'' + y", "linear_cc",
        "undetermined_coefficients", "notation")
    add("uc-spaces", "y''  +  3 y'  +  2 y  =  e^x", "linear_cc",
        "undetermined_coefficients", "notation")
    add("uc-both-sides", "y'' + y = e^x + sin(x)", "linear_cc",
        "undetermined_coefficients", "notation")

    for roots in ([1, 4], [-2, -3], [0, 1], [sp.I, -sp.I]):
        label = "-".join(str(r) for r in roots)
        for rhs in ("x^3 + x", "e^(3x)", "sin(x) + x", "e^x x^2"):
            add(f"uc3-{label}-{rhs}", _uc(list(roots), rhs), "linear_cc",
                "undetermined_coefficients", "uc")
    for rhs in ("x e^(2x)", "x cos(x)", "e^(-x) sin(2x)"):
        add(f"uc3-order3-{rhs}", _uc([1, 2, 2], rhs), "linear_cc",
            "undetermined_coefficients", "uc")
    for a in (2, -2):
        for k in (1, 2):
            add(f"sep3-{a}-{k}", f"y' = {a}x^{k} y^2", "separable",
                "separable", "separable")
    for b in (2, 3):
        add(f"bernoulli4-{b}", f"y' - y = {b}x^2 y^3", "bernoulli",
            "bernoulli", "bernoulli")
    for text in ("x^2 y'' + 2x y' - 2y = 0", "x^2 y'' - 3x y' + 4y = 0",
                 "x^2 y'' + 5x y' + 4y = 0"):
        add(f"cauchy2-{len(cases)}", text, "linear_higher", "cauchy_euler",
            "cauchy_euler")
    for rhs in ("x^3", "e^(2x)", "cos(3x)"):
        add(f"direct2-{rhs}", f"y'' = {rhs}", "direct_integration",
            "direct_integration", "direct_integration")
    for a in (2, 3):
        for rhs in ("e^(2x)", "x^2 + x", "cos(x)"):
            add(f"missing-y2-{a}-{rhs}", f"y'' + {a}y' = {rhs}", "linear_cc",
                "undetermined_coefficients", "missing_y")
    add("notation-fraction", "y'' + 1/4 y = e^x", "linear_cc",
        "undetermined_coefficients", "notation")
    add("notation-neg", "y'' - y = -e^x", "linear_cc",
        "undetermined_coefficients", "notation")
    add("notation-zero", "y'' + 0y' + y = cos(x)", "linear_cc",
        "undetermined_coefficients", "notation")

    for k in (1, 2):
        for m in (1, 2, 3):
            add(f"sep4-{k}-{m}", f"y' = 4x^{k} y^{m}", "separable",
                "separable", "separable")
    for a in (3, -4):
        for rhs in ("e^x", "x^2", "sin(x)"):
            add(f"lin2-{a}-{rhs}", f"y' + {a}y = {rhs}", "linear",
                "integrating_factor", "linear_first_order")
    for a in (2, 3):
        add(f"exact2-{a}", f"({a}x + 2y) + (2x + {a}y) y' = 0", "exact",
            "exact", "exact_first_order")
    add("cauchy3", "x^3 y''' + 3x^2 y'' - 2x y' + 2y = 0", "linear_higher",
        "cauchy_euler", "cauchy_euler")
    add("cauchy4", "x^2 y'' + 2x y' = x^3", "linear_higher", "cauchy_euler",
        "cauchy_euler")
    add("notation-order", "y'''' - y = 0", "linear_cc",
        "characteristic_equation", "notation")
    add("notation-pow", "y'' + y = cos(x)^2", "linear_cc",
        "undetermined_coefficients", "notation")

    return cases


if __name__ == "__main__":
    items = corpus()
    print(f"{len(items)} cases")
    from collections import Counter

    print(Counter(c.family for c in items))

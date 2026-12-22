"""Round-trip check for the LaTeX -> project-syntax converter.

For every expression: print it as LaTeX with SymPy, convert it back with
`ode_solve({"mode":"latex"})`, parse the result with the core parser, and compare
the canonical plain forms.  Failures are listed with both spellings.

    python3 python/tests/compare_latex.py [--random 300]

Writes reports/converter.md and exits non-zero when the pass rate is below 98%.
"""

from __future__ import annotations

import argparse
import ctypes
import json
import math
import random
import sys
from pathlib import Path

import sympy as sp

ROOT = Path(__file__).resolve().parents[2]


def load_lib() -> ctypes.CDLL:
    candidates = [
        ROOT / "core" / "build" / "lib" / "libodecore.so",
        ROOT / "core" / "build" / "libodecore.so",
    ]
    for path in candidates:
        if path.exists():
            lib = ctypes.CDLL(str(path))
            lib.ode_solve.argtypes = [ctypes.c_char_p]
            lib.ode_solve.restype = ctypes.c_void_p
            lib.ode_free.argtypes = [ctypes.c_void_p]
            return lib
    raise SystemExit("build the core first: cmake --build core/build")


class Engine:
    def __init__(self) -> None:
        self.lib = load_lib()

    def solve(self, payload: dict) -> dict:
        ptr = self.lib.ode_solve(json.dumps(payload).encode())
        try:
            return json.loads(ctypes.string_at(ptr).decode("utf-8"))
        finally:
            self.lib.ode_free(ptr)


# Expressions written in the project syntax.  These are the shapes the app
# actually feeds the solver.
FIXED = [
    "y' = y",
    "y' = x/y",
    "y'' + y = 0",
    "y'' - 3*y' + 2*y = 0",
    "y = x*y' + (y')^2",
    "(x+y)dx + (x+2y)dy = 0",
    "x^2 + 2*x + 1",
    "(x+1)/(x-1)",
    "sqrt(x^2+1)",
    "sin(x)*cos(x)",
    "exp(-x)",
    "ln(abs(y))",
    "x^(1/3)",
    "2*x^3 - 5*x + 7",
    "(x^2-1)/(x^2+2*x+1)",
    "sin(x)^2 + cos(x)^2",
    "x*exp(x)",
    "1/(1+x^2)",
    "sqrt(x)/(1+x)",
    "3*sin(2*x) + 4*cos(2*x)",
    "x^2*exp(-x)",
    "ln(x)/x",
    "tan(x)",
    "atan(x)",
    "x/(x^2+1)",
    "5",
    "-7*x",
    "x*y",
    "2*x*y + y^2",
    "abs(x-1)",
    "sqrt(2)*x",
    "pi*x",
    "(x+1)^3",
    "exp(x)*sin(x)",
    "x^4 - 2*x^2 + 1",
    "1/sqrt(x)",
    "sin(x)/x",
    "x^2 + y^2",
    "3*x - 2*y + 1",
]


# Expressions SymPy cannot print (primes, differentials) get the LaTeX a
# recognizer would actually emit for them.
HAND_LATEX = {
    "y' = y": "y' = y",
    "y' = x/y": "y' = \\frac{x}{y}",
    "y'' + y = 0": "y'' + y = 0",
    "y'' - 3*y' + 2*y = 0": "y'' - 3y' + 2y = 0",
    "y = x*y' + (y')^2": "y = x y' + (y')^{2}",
    "(x+y)dx + (x+2y)dy = 0": "(x+y)dx + (x+2y)dy = 0",
}


def random_expr(rng: random.Random, depth: int = 3) -> str:
    """Random valid expression in the project syntax."""
    if depth <= 0:
        return rng.choice(["x", "y", "1", "2", "3", "5", "7", "pi"])
    kind = rng.choice(["add", "sub", "mul", "div", "pow", "sqrt", "sin", "cos", "exp", "ln", "num"])
    a = random_expr(rng, depth - 1)
    b = random_expr(rng, depth - 1)
    if kind == "add":
        return f"({a} + {b})"
    if kind == "sub":
        return f"({a} - {b})"
    if kind == "mul":
        return f"({a}*{b})"
    if kind == "div":
        return f"({a})/({b})"
    if kind == "pow":
        return f"({a})^({rng.choice(['2', '3', '-1', '1/2'])})"
    if kind == "sqrt":
        return f"sqrt({a})"
    if kind == "sin":
        return f"sin({a})"
    if kind == "cos":
        return f"cos({a})"
    if kind == "exp":
        return f"exp({a})"
    if kind == "ln":
        return f"ln({a})"
    return rng.choice(["4", "9", "12"])


def to_sympy(text: str):
    """Project syntax -> SymPy.  Only the subset the generator can emit."""
    s = text.replace("^", "**")
    local = {
        "sqrt": sp.sqrt, "sin": sp.sin, "cos": sp.cos, "tan": sp.tan,
        "exp": sp.exp, "ln": sp.log, "abs": sp.Abs, "pi": sp.pi,
        "e": sp.E, "x": sp.Symbol("x"), "y": sp.Symbol("y"),
    }
    return sp.sympify(s, locals=local)


def latex_variants(expr) -> list[str]:
    plain = sp.latex(expr, mul_symbol="dot", fold_short_frac=False)
    tight = sp.latex(expr, mul_symbol=None, fold_short_frac=True)
    return [plain, tight]


def numeric_equal(a: str, b: str, rng: random.Random) -> bool:
    """Compare two project-syntax strings at random points."""
    try:
        ea, eb = to_sympy(a), to_sympy(b)
    except Exception:
        return False
    for _ in range(8):
        point = {sp.Symbol("x"): rng.uniform(-2.5, 2.5), sp.Symbol("y"): rng.uniform(-2.5, 2.5)}
        try:
            va = complex(ea.subs(point).evalf())
            vb = complex(eb.subs(point).evalf())
        except Exception:
            return False
        if not (math.isfinite(va.real) and math.isfinite(vb.real)):
            continue
        if abs(va - vb) > 1e-6 * max(1.0, abs(va)):
            return False
    return True


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--random", type=int, default=300)
    ap.add_argument("--out", default=str(ROOT / "reports" / "converter.md"))
    args = ap.parse_args()

    engine = Engine()
    rng = random.Random(20261129)

    corpus = list(FIXED)
    seen = set(corpus)
    while len(corpus) < len(FIXED) + args.random:
        e = random_expr(rng)
        if e not in seen:
            seen.add(e)
            corpus.append(e)

    rows = []
    skipped = []
    passed = 0
    for text in corpus:
        if text in HAND_LATEX:
            variants = [HAND_LATEX[text]]
            latex_for_row = variants[0]
        else:
            try:
                expr = to_sympy(text)
            except Exception as exc:  # pragma: no cover - generator bug
                rows.append((text, "", "", f"sympy: {exc}"))
                continue
            variants = latex_variants(expr)
            latex_for_row = variants[0]
            # SymPy rewrites some real inputs onto a complex branch (log of a
            # negative number, |exp(y)| -> exp(re(y)), 1/sin(pi)).  Those are
            # SymPy's algebra, not the converter's; skip them and say so.
            if getattr(expr, "is_real", True) is False:
                skipped.append((text, latex_for_row, "SymPy rewrote the input (complex branch)"))
                continue
            marker = ("i \\cdot \\pi", "\\operatorname{re}", "\\operatorname{im}",
                      "\\tilde", "\\infty", "\\Re", "\\Im", " e^{i ")
            if any(m in latex_for_row for m in marker):
                skipped.append((text, latex_for_row, "SymPy rewrote the input (complex branch)"))
                continue
        ok_any = False
        detail = ""
        for latex in variants:
            conv = engine.solve({"mode": "latex", "input": latex})
            if not conv.get("ok"):
                detail = f"convert: {conv.get('error')}"
                continue
            parsed = engine.solve({"mode": "parse", "input": conv["expr"]})
            if not parsed.get("ok"):
                detail = f"parse: {parsed.get('error')}"
                continue
            want = engine.solve({"mode": "parse", "input": text})
            got_plain = (parsed.get("normalized") or {}).get("plain", "")
            want_plain = (want.get("normalized") or {}).get("plain", "") if want.get("ok") else ""
            if got_plain == want_plain:
                ok_any = True
                break
            if want_plain and numeric_equal(got_plain, want_plain, rng):
                ok_any = True
                detail = "equal numerically, different canonical form"
                break
            detail = f"{got_plain} != {want_plain}"
        if ok_any:
            passed += 1
        else:
            rows.append((text, latex_for_row, "", detail))

    considered = len(corpus) - len(skipped)
    total = considered
    rate = passed / considered if considered else 0.0
    lines = [
        "# LaTeX -> project syntax converter",
        "",
        f"Corpus: {len(FIXED)} hand-written expressions plus {args.random} random "
        f"trees. {len(skipped)} were skipped because SymPy rewrote them onto a "
        f"complex branch, leaving {considered} considered. Each is printed with "
        "SymPy in two variants "
        "(explicit `\\cdot`, folded fractions), converted by the core, parsed, "
        "and compared with the canonical form of the original.",
        "",
        f"**Pass rate: {passed}/{total} = {rate:.1%}** (target 98%).",
        "",
    ]
    if rows:
        lines += ["## Failures", "", "| input | latex | reason |", "|---|---|---|"]
        for text, latex, _, detail in rows[:60]:
            lines.append(f"| `{text}` | `{latex}` | {detail} |")
        lines.append("")
    else:
        lines += ["No failures.", ""]
    if skipped:
        lines += ["## Skipped", "", "| input | latex | reason |", "|---|---|---|"]
        for text, latex, reason in skipped[:40]:
            lines.append(f"| `{text}` | `{latex}` | {reason} |")
        lines.append("")
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(lines), encoding="utf-8")
    print(f"{passed}/{total} = {rate:.1%}")
    for text, latex, _, detail in rows[:15]:
        print(f"  FAIL {text}\n       latex: {latex}\n       {detail}")
    return 0 if rate >= 0.98 else 1


if __name__ == "__main__":
    raise SystemExit(main())

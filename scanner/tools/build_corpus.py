#!/usr/bin/env python3
"""Build the committed scanner corpus: 50 typed cases and 50 rendered pages.

The typed half is solver data: a project-syntax input and the exact answer the
core must return.  The rendered half is recognizer data: a LaTeX formula, the
clean render and the photo-like render.  `run_corpus.py` feeds the rendered
pages to the on-device ONNX reader and the recovered text to the core.

Only matplotlib and Pillow are needed.  Run from the repository root:

    python3 scanner/tools/build_corpus.py
"""

from __future__ import annotations

import io
import json
import pathlib
import sys

import numpy as np
from matplotlib import mathtext
from matplotlib.font_manager import FontProperties
from PIL import Image, ImageFilter

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "scanner" / "corpus"
RENDERED = OUT / "rendered"

# Project syntax -> the exact answer.  `solution` is compared when there is no
# root set; `roots` is compared as an unordered set.  `ok: false` with an error
# code is a result too: the engine must not invent a value.
TYPED = [
    ("arithmetic_add", "2+3*4", {"solution": "14"}),
    ("arithmetic_fraction", "1/2+1/3", {"solution": "5/6"}),
    ("arithmetic_root", "sqrt(8)", {"solution": "2*sqrt(2)"}),
    ("arithmetic_power", "2^10", {"solution": "1024"}),
    ("log_natural", "ln(e^3)", {"solution": "3"}),
    ("log_base", "log(8,2)", {"solution": "3"}),
    ("trig_sin", "sin(pi/6)", {"solution": "1/2"}),
    ("trig_cos", "cos(0)", {"solution": "1"}),
    ("trig_tan", "tan(pi/4)", {"solution": "1"}),
    ("expand_square", "(x+1)^2", {"solution": "x^2 + 2*x + 1"}),
    ("quadratic_roots", "x^2-4=0", {"roots": ["2", "-2"]}),
    ("quadratic_monic", "x^2-5*x+6=0", {"roots": ["3", "2"]}),
    ("linear_simple", "2*x+3=7", {"roots": ["2"]}),
    ("linear_both_sides", "3*x-4=2*x+1", {"roots": ["5"]}),
    ("quadratic_plain", "x^2=9", {"roots": ["3", "-3"]}),
    ("log_equation", "log(x)=2", {"roots": ["e^2"]}),
    ("exp_equation", "exp(x)=5", {"roots": ["ln(5)"]}),
    ("trig_family", "sin(x)=0", {"roots": ["n*pi"]}),
    ("derivative_poly", "diff(x^3,x)", {"solution": "3*x^2"}),
    ("derivative_trig", "diff(sin(x),x)", {"solution": "cos(x)"}),
    ("derivative_product", "diff(x^2*exp(x),x)", {"solution": "x*exp(x)*(x + 2)"}),
    ("integral_poly", "integral(x^2,x)", {"solution": "1/3*x^3"}),
    ("integral_linear", "integral(2*x,x)", {"solution": "x^2"}),
    ("integral_definite", "integral(x^2,x,0,1)", {"solution": "1/3"}),
    ("integral_sin", "integral(sin(x),x,0,pi)", {"solution": "2"}),
    ("limit_sinc", "lim(sin(x)/x,x->0)", {"solution": "1"}),
    ("limit_cosine", "lim((1-cos(x))/x^2,x->0)", {"solution": "1/2"}),
    ("series_basel", "sum(1/n^2,n=1,inf)", {"solution": "1/6*pi^2"}),
    ("series_geometric", "sum(1/2^n,n=1,inf)", {"solution": "1"}),
    ("matrix_det", "det([[1,2],[3,4]])", {"solution": "det(A) = -2"}),
    ("matrix_det_diag", "det([[2,0],[0,3]])", {"solution": "det(A) = 6"}),
    (
        "matrix_inverse",
        "inverse([[1,2],[3,4]])",
        {"solution": "A^{-1} = [[-2, 1]; [3/2, -1/2]]"},
    ),
    (
        "matrix_rank",
        "rank([[1,2],[2,4]])",
        {"solution": "rank(A) = 1,  nullity(A) = 1"},
    ),
    (
        "matrix_transpose",
        "transpose([[1,2,3],[4,5,6]])",
        {"solution": "[[1,4],[2,5],[3,6]]"},
    ),
    (
        "matrix_multiply",
        "multiply([[1,2],[3,4]],[[5,6],[7,8]])",
        {"solution": "[[19,22],[43,50]]"},
    ),
    ("factor_difference", "factor(x^2-1)", {"solution": "(x - 1)*(x + 1)"}),
    ("factor_monic", "factor(x^2-5*x+6)", {"solution": "(x - 3)*(x - 2)"}),
    ("factor_cubic", "factor(x^3-x)", {"solution": "x*(x - 1)*(x + 1)"}),
    ("expand_cube", "expand((x+2)^3)", {"solution": "x^3 + 6*x^2 + 12*x + 8"}),
    ("expand_diff", "expand((x-1)*(x+1))", {"solution": "x^2 - 1"}),
    ("cubic_roots", "x^3-6*x^2+11*x-6=0", {"roots": ["1", "3", "2"]}),
    ("quartic_roots", "x^4-16=0", {"roots": ["-2", "2"]}),
    ("no_real_root", "x^2+1=0", {"ok": False, "error": "no_real_roots"}),
    ("rational_sum", "1/(x-1)+1/(x+1)", {"solution": "2*x/(x^2 - 1)"}),
    ("rational_cancel", "(x^2-1)/(x-1)", {"solution": "x + 1"}),
    ("exp_power_equation", "2^(x+1)=8", {"roots": ["2"]}),
    ("exp_natural", "e^(2*x)=e^4", {"roots": ["2"]}),
    ("absolute", "abs(-7)", {"solution": "7"}),
    ("root_sum", "sqrt(16)+sqrt(9)", {"solution": "7"}),
    ("linear_fraction", "x/2+1=4", {"roots": ["6"]}),
]

# LaTeX -> the canonical project text the document converter must produce for
# a correct reading.  Expressions are checked with the strict converter at
# build time, so a typo fails here rather than in the report.
RENDERED_EXPRESSIONS = [
    (r"$3+4$", "3+4"),
    (r"$12-5$", "12-5"),
    (r"$6\cdot 7$", "6*7"),
    (r"$2^{5}$", "2^5"),
    (r"$\sqrt{16}$", "sqrt(16)"),
    (r"$\frac{1}{2}+\frac{1}{3}$", "1/2+1/3"),
    (r"$\frac{3}{4}$", "3/4"),
    (r"$\frac{2}{3}$", "2/3"),
    (r"$\frac{7}{8}$", "7/8"),
    (r"$\frac{x}{2}$", "x/2"),
    (r"$3x+5=2x-7$", "3x+5=2x-7"),
    (r"$x^{2}-5x+6=0$", "x^2-5x+6=0"),
    (r"$2x+3=7$", "2x+3=7"),
    (r"$x/2+1=4$", "x/2+1=4"),
    (r"$4x-9=y+3$", "4x-9=y+3"),
    (r"$\frac{x+1}{x-3}=2$", "(x+1)/(x-3)=2"),
    (r"$\sqrt{x^{2}+9}=x-1$", "sqrt(x^2+9)=x-1"),
    (r"$2^{x+1}=8$", "2^(x+1)=8"),
    (r"$e^{2x}=e^{4}$", "e^(2x)=e^4"),
    (r"$2^{3x}=64$", "2^(3x)=64"),
    (r"$\ln(x+1)+\ln(x-1)=0$", "ln(x+1)+ln(x-1)=0"),
    (r"$\ln(1)$", "ln(1)"),
    (r"$\log(x)=2$", "ln(x)=2"),
    (r"$\ln(e^3)$", "ln(e^3)"),
    (r"$\sin(2x)=\cos(x)$", "sin(2x)=cos(x)"),
    (r"$\cos(0)$", "cos(0)"),
    (r"$\tan(\pi/4)$", "tan(pi/4)"),
    (r"$\sin(\pi/6)$", "sin(pi/6)"),
    (r"$\sin 0$", "sin(0)"),
    (r"$\cos(\pi)$", "cos(pi)"),
    (r"$\frac{dy}{dx}=3x^{2}-2x$", "(dy)/(dx)=3x^2-2x"),
    (r"$f'(x)=2x$", "f'x=2x"),
    (r"$(x+1)^{2}$", "(x+1)^2"),
    (r"$(x-1)(x+1)$", "(x-1)(x+1)"),
    (r"$(x+2)^{3}$", "(x+2)^3"),
    (r"$\frac{x^{2}-1}{x+2}$", "(x^2-1)/(x+2)"),
    (r"$\frac{1}{x-1}+\frac{1}{x+1}$", "1/(x-1)+1/(x+1)"),
    (r"$\frac{x^{2}-4}{x-2}$", "(x^2-4)/(x-2)"),
    (r"$x^{2}-4=0$", "x^2-4=0"),
    (r"$x^{3}-x=0$", "x^3-x=0"),
    (r"$x^{3}=8$", "x^3=8"),
    (r"$\sqrt{x+1}=2$", "sqrt(x+1)=2"),
    (r"$\int_{0}^{1} x^{2}\,dx$", "integral(x^2, x, 0, 1)"),
    (r"$\int \sin(x)\,dx$", "integral(sin(x), x)"),
    (r"$\int x^{2}\,dx$", "integral(x^2, x)"),
    (r"$\lim_{x\to 0} \frac{\sin x}{x}$", "lim(sin(x)/x, x->0)"),
    (r"$\lim_{x\to\infty} \frac{1}{x}$", "lim(1/x, x->inf)"),
    (r"$\sum_{n=1}^{\infty} \frac{1}{n^{2}}$", "sum(1/(n^2), n=1, inf)"),
    (r"$\sum_{n=1}^{\infty} \frac{1}{2^{n}}$", "sum(1/(2^n), n=1, inf)"),
    (r"$2x+1=5$", "2x+1=5"),
]


def render(tex: str, dpi: int) -> Image.Image:
    buffer = io.BytesIO()
    mathtext.math_to_image(
        tex, buffer, dpi=dpi, prop=FontProperties(size=48), format="png"
    )
    buffer.seek(0)
    glyphs = Image.open(buffer).convert("RGBA")
    pad = 24
    canvas = Image.new(
        "RGBA",
        (glyphs.width + 2 * pad, glyphs.height + 2 * pad),
        (255, 255, 255, 255),
    )
    canvas.alpha_composite(glyphs, (pad, pad))
    return canvas.convert("L")


def degrade(image: Image.Image, seed: int) -> Image.Image:
    """Photo-like version: tilt, blur, uneven light and sensor noise."""
    rng = np.random.default_rng(seed)
    out = image.rotate(2.5, resample=Image.BICUBIC, fillcolor=255, expand=True)
    out = out.filter(ImageFilter.GaussianBlur(1.1))
    pixels = np.asarray(out, dtype=np.float32)
    gradient = np.linspace(0.82, 1.0, pixels.shape[1], dtype=np.float32)
    pixels = pixels * gradient[None, :]
    shadow = np.full_like(pixels, 22.0)
    shadow[8:, 10:] = 0.0
    pixels = np.clip(pixels - shadow, 0, 255)
    noise = rng.normal(0.0, 9.0, pixels.shape)
    return Image.fromarray(np.clip(pixels + noise, 0, 255).astype(np.uint8), "L")


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    RENDERED.mkdir(parents=True, exist_ok=True)

    with (OUT / "typed.jsonl").open("w", encoding="utf-8") as handle:
        for name, text, expect in TYPED:
            handle.write(
                json.dumps(
                    {"id": name, "input": text, "expect": expect},
                    ensure_ascii=False,
                )
                + "\n"
            )

    with (RENDERED / "manifest.jsonl").open("w", encoding="utf-8") as handle:
        for index, (latex, expected) in enumerate(RENDERED_EXPRESSIONS):
            name = f"case_{index:02d}"
            clean = render(latex, 200)
            clean.save(RENDERED / f"{name}.png")
            degrade(clean, seed=index).save(RENDERED / f"{name}_photo.png")
            handle.write(
                json.dumps(
                    {
                        "id": name,
                        "latex": latex,
                        "expect_text": expected,
                    },
                    ensure_ascii=False,
                )
                + "\n"
            )

    print(
        f"typed: {len(TYPED)} cases, rendered: {len(RENDERED_EXPRESSIONS)} pages "
        f"({2 * len(RENDERED_EXPRESSIONS)} images)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())

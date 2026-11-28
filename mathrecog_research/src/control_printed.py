"""Printed-formula control: render each label with real TeX, read it back.

This isolates the handwriting penalty from harness errors. If the model reads
TeX-rendered labels well and rendered inks badly, the pipeline is sound and the
gap is the handwriting domain.
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
import onnxruntime as ort
from PIL import Image
from tokenizers import Tokenizer

sys.path.insert(0, str(Path(__file__).parent))

from inkml import list_split, read_inkml  # noqa: E402
from normalize import normalize, token_error_rate  # noqa: E402
from run_eval import MODEL_DIR, DATA_DIR, greedy_decode, preprocess  # noqa: E402

TEX_TEMPLATE = r"""\documentclass[12pt]{article}
\usepackage{amsmath,amssymb}
\pagestyle{empty}
\begin{document}
$\displaystyle %s $
\end{document}
"""


def render_tex(label: str, workdir: Path) -> Image.Image | None:
    tex = workdir / "expr.tex"
    tex.write_text(TEX_TEMPLATE % label)
    try:
        subprocess.run(["latex", "-interaction=nonstopmode", "-halt-on-error", "expr.tex"],
                       cwd=workdir, check=True, capture_output=True, timeout=30)
        subprocess.run(["dvipng", "-D", "300", "-T", "tight", "-bg", "White", "-fg", "Black",
                        "-o", "expr.png", "expr.dvi"],
                       cwd=workdir, check=True, capture_output=True, timeout=30)
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
        return None
    return Image.open(workdir / "expr.png").convert("L")


def main() -> int:
    limit = int(sys.argv[1]) if len(sys.argv) > 1 else 50
    encoder = ort.InferenceSession(str(MODEL_DIR / "encoder_model.onnx"), providers=["CPUExecutionProvider"])
    decoder = ort.InferenceSession(str(MODEL_DIR / "decoder_model.onnx"), providers=["CPUExecutionProvider"])
    tok = Tokenizer.from_file(str(MODEL_DIR / "tokenizer.json"))

    files = list_split(DATA_DIR, "test")[:limit]
    results, skipped = [], 0
    with tempfile.TemporaryDirectory() as tmp:
        workdir = Path(tmp)
        for n, path in enumerate(files, 1):
            label = read_inkml(path).label
            img = render_tex(label, workdir)
            if img is None:
                skipped += 1
                continue
            ids = greedy_decode(encoder, decoder, preprocess(img), 96)
            pred = tok.decode(ids).strip()
            results.append({
                "id": path.stem,
                "truth": label,
                "pred": pred,
                "exact": normalize(pred) == normalize(label),
                "ter": token_error_rate(normalize(pred), normalize(label)),
            })
            if n % 10 == 0:
                print(f"{n}/{len(files)} compiled={len(results)} skipped={skipped} "
                      f"exact={sum(r['exact'] for r in results)}", flush=True)

    exact = sum(r["exact"] for r in results)
    summary = {
        "control": "printed TeX rendering",
        "n": len(results),
        "skipped_tex_failures": skipped,
        "exp_rate": exact / max(1, len(results)),
        "mean_ter": float(np.mean([r["ter"] for r in results])) if results else None,
    }
    out = Path(__file__).resolve().parent.parent / "reports" / "control_printed.jsonl"
    out.write_text("\n".join(json.dumps(r, ensure_ascii=False) for r in results) + "\n")
    print(json.dumps(summary, indent=2))
    (out.parent / "control_printed_summary.json").write_text(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

"""Renderer parameter sweep for the distance-field renderer (Phase 3.1).

Tuning happens on the `train` split (never on `test`); the chosen settings are
then measured once on `test`.

Usage: .venv/bin/python src/sweep_render.py --split train --limit 60
"""

from __future__ import annotations

import argparse
import itertools
import json
import sys
import time
from pathlib import Path

import numpy as np
import onnxruntime as ort
from PIL import Image
from tokenizers import Tokenizer

sys.path.insert(0, str(Path(__file__).parent))

from inkml import list_split, read_inkml  # noqa: E402
from normalize import normalize, token_error_rate  # noqa: E402
from render_df import render_field  # noqa: E402
from run_eval import greedy_decode, preprocess  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
MODEL_DIR = ROOT / "models" / "pix2text-mfr-int8"
DATA_DIR = ROOT / "data" / "mathwriting-2024-excerpt"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--split", default="train")
    ap.add_argument("--limit", type=int, default=60)
    ap.add_argument("--out", default=str(ROOT / "reports" / "render_sweep_df.json"))
    args = ap.parse_args()

    encoder = ort.InferenceSession(str(MODEL_DIR / "encoder_model.onnx"), providers=["CPUExecutionProvider"])
    decoder = ort.InferenceSession(str(MODEL_DIR / "decoder_model.onnx"), providers=["CPUExecutionProvider"])
    tok = Tokenizer.from_file(str(MODEL_DIR / "tokenizer.json"))
    files = list_split(DATA_DIR, args.split)[: args.limit]
    inks = [(p, read_inkml(p)) for p in files]

    rows = []
    for height, width in itertools.product((96, 128, 160), (2.0, 3.0, 4.0)):
        exact = 0
        ters = []
        lat = []
        for _, ink in inks:
            field = render_field(ink, target_height=height, stroke_width=width)
            img = Image.fromarray(np.clip(field * 255.0 + 0.5, 0, 255).astype(np.uint8), mode="L")
            t0 = time.time()
            ids = greedy_decode(encoder, decoder, preprocess(img), 96)
            lat.append(time.time() - t0)
            pred = tok.decode(ids).strip()
            exact += normalize(pred) == normalize(ink.label)
            ters.append(token_error_rate(normalize(pred), normalize(ink.label)))
        row = {
            "target_height": height,
            "stroke_width": width,
            "n": len(inks),
            "exp_rate": exact / len(inks),
            "mean_ter": float(np.mean(ters)),
            "mean_latency_s": float(np.mean(lat)),
        }
        rows.append(row)
        print(json.dumps(row), flush=True)

    best = max(rows, key=lambda r: (r["exp_rate"], -r["mean_ter"]))
    Path(args.out).write_text(json.dumps({"split": args.split, "rows": rows, "best": best}, indent=2))
    print("best:", json.dumps(best))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

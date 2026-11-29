"""Run us4/trocr-mathwriting (TrOCR fine-tuned on MathWriting) on the inks.

This is the only public checkpoint trained on MathWriting itself, so it is the
best available answer to "how high can a MathWriting model go on this data".
"""

from __future__ import annotations

import argparse
import json
import sys
import time
from pathlib import Path

import numpy as np
import torch
from PIL import Image
from transformers import TrOCRProcessor, VisionEncoderDecoderModel

sys.path.insert(0, str(Path(__file__).parent))

from inkml import list_split, read_inkml  # noqa: E402
from normalize import edit_distance, normalize, token_error_rate, tokenize  # noqa: E402
from render import render_ink  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
MODEL_DIR = ROOT / "models" / "trocr-mathwriting"
DATA_DIR = ROOT / "data" / "mathwriting-2024-excerpt"


def load() -> tuple[TrOCRProcessor, VisionEncoderDecoderModel]:
    processor = TrOCRProcessor.from_pretrained(str(MODEL_DIR))
    model = VisionEncoderDecoderModel.from_pretrained(str(MODEL_DIR))
    model.eval()
    return processor, model


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--split", default="test")
    ap.add_argument("--limit", type=int, default=50)
    ap.add_argument("--beams", type=int, default=1)
    ap.add_argument("--max-length", type=int, default=96)
    ap.add_argument("--out", default="eval_trocr_mathwriting")
    args = ap.parse_args()

    processor, model = load()
    files = list_split(DATA_DIR, args.split)[: args.limit]
    rows = []
    started = time.time()
    with torch.inference_mode():
        for n, path in enumerate(files, 1):
            ink = read_inkml(path)
            img = render_ink(ink).convert("RGB")
            pixel_values = processor(images=img, return_tensors="pt").pixel_values
            t0 = time.time()
            ids = model.generate(
                pixel_values,
                max_length=args.max_length,
                num_beams=args.beams,
                early_stopping=True,
                no_repeat_ngram_size=3,
            )
            latency = time.time() - t0
            pred = processor.batch_decode(ids, skip_special_tokens=True)[0].strip()
            truth = ink.label
            p, t = normalize(pred), normalize(truth)
            rows.append({
                "id": path.stem,
                "truth": truth,
                "pred": pred,
                "exact": p == t,
                "dist": edit_distance(tokenize(p), tokenize(t)),
                "ter": token_error_rate(p, t),
                "latency_s": round(latency, 3),
            })
            if n % 10 == 0:
                print(f"{n}/{len(files)} exact={sum(r['exact'] for r in rows)} "
                      f"mean_latency={np.mean([r['latency_s'] for r in rows]):.2f}s", flush=True)

    exact = sum(r["exact"] for r in rows)
    summary = {
        "model": "us4/trocr-mathwriting",
        "split": args.split,
        "n": len(rows),
        "beams": args.beams,
        "exp_rate": exact / len(rows),
        "within_1_token": sum(r["dist"] <= 1 for r in rows) / len(rows),
        "mean_ter": float(np.mean([r["ter"] for r in rows])),
        "mean_latency_s": float(np.mean([r["latency_s"] for r in rows])),
        "wall_s": round(time.time() - started, 1),
    }
    stem = f"{args.out}_{args.split}_beam{args.beams}"
    (ROOT / "reports" / f"{stem}.jsonl").write_text(
        "\n".join(json.dumps(r, ensure_ascii=False) for r in rows) + "\n")
    (ROOT / "reports" / f"{stem}_summary.json").write_text(json.dumps(summary, indent=2))
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

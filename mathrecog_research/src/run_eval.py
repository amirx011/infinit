"""Run pix2text-mfr (ONNX) on rendered MathWriting inks and report ExpRate.

Usage: .venv/bin/python src/run_eval.py --split test --limit 100
"""

from __future__ import annotations

import argparse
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
from render import render_ink  # noqa: E402
from render_df import render_field  # noqa: E402
from preprocess_ref import preprocess as preprocess_ref  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
MODEL_DIR = ROOT / "models" / "pix2text-mfr"
DATA_DIR = ROOT / "data" / "mathwriting-2024-excerpt"

BOS = 1
START = 2
EOS = 2
PAD = 0


def preprocess(img: Image.Image, size: int = 384) -> np.ndarray:
    img = img.convert("RGB").resize((size, size), Image.BICUBIC)
    arr = np.asarray(img, dtype=np.float32) / 255.0
    arr = (arr - 0.5) / 0.5
    return arr.transpose(2, 0, 1)[None, ...]


def greedy_decode(encoder, decoder, pixels: np.ndarray, max_new_tokens: int) -> list[int]:
    hidden = encoder.run(None, {"pixel_values": pixels})[0]
    ids = [START]
    for _ in range(max_new_tokens):
        logits = decoder.run(None, {"input_ids": np.array([ids], dtype=np.int64),
                                    "encoder_hidden_states": hidden})[0]
        nxt = int(logits[0, -1].argmax())
        if nxt == EOS:
            break
        ids.append(nxt)
    return ids[1:]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--split", default="test")
    ap.add_argument("--limit", type=int, default=100)
    ap.add_argument("--max-new-tokens", type=int, default=96)
    ap.add_argument("--out", default=str(ROOT / "reports" / "eval_pix2text.jsonl"))
    ap.add_argument("--model-dir", default=str(MODEL_DIR))
    ap.add_argument("--tag", default="pix2text-mfr")
    ap.add_argument("--renderer", choices=("pil", "df"), default="pil")
    ap.add_argument("--stroke-width", type=float, default=3.0)
    ap.add_argument("--target-height", type=int, default=128)
    ap.add_argument("--preprocess", choices=("pil", "ref"), default="pil")
    ap.add_argument("--sample-list", default="",
                    help="JSON with a \"samples\" list of {id, split}; overrides --split")
    args = ap.parse_args()

    model_dir = Path(args.model_dir)
    encoder = ort.InferenceSession(str(model_dir / "encoder_model.onnx"), providers=["CPUExecutionProvider"])
    decoder = ort.InferenceSession(str(model_dir / "decoder_model.onnx"), providers=["CPUExecutionProvider"])
    tok = Tokenizer.from_file(str(model_dir / "tokenizer.json"))

    if args.sample_list:
        payload = json.loads(Path(args.sample_list).read_text())
        files = []
        for sample in payload["samples"]:
            files.append(DATA_DIR / sample.get("split", "test") / (sample["id"] + ".inkml"))
        if args.limit:
            files = files[: args.limit]
    else:
        files = list_split(DATA_DIR, args.split)[: args.limit]
    results = []
    started = time.time()
    for n, path in enumerate(files, 1):
        ink = read_inkml(path)
        if args.renderer == "df":
            field = render_field(  # float32, 0 = ink
                ink,
                target_height=args.target_height,
                stroke_width=args.stroke_width,
            )
            img = Image.fromarray(
                np.clip(field * 255.0 + 0.5, 0, 255).astype(np.uint8), mode="L"
            )
        else:
            img = render_ink(ink)
        t0 = time.time()
        pixels = (preprocess_ref(np.asarray(img, dtype=np.uint8))
                  if args.preprocess == "ref" else preprocess(img))
        ids = greedy_decode(encoder, decoder, pixels, args.max_new_tokens)
        latency = time.time() - t0
        pred = tok.decode(ids).strip()
        truth = ink.label
        exact = normalize(pred) == normalize(truth)
        results.append({
            "id": path.stem,
            "truth": truth,
            "pred": pred,
            "exact": exact,
            "ter": token_error_rate(normalize(pred), normalize(truth)),
            "latency_s": round(latency, 3),
            "img_size": img.size,
        })
        if n % 10 == 0:
            print(f"{n}/{len(files)} exact={sum(r['exact'] for r in results)} "
                  f"mean_latency={np.mean([r['latency_s'] for r in results]):.2f}s", flush=True)

    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(json.dumps(r, ensure_ascii=False) for r in results) + "\n")

    exact = sum(r["exact"] for r in results)
    summary = {
        "model": args.tag,
        "renderer": args.renderer,
        "preprocess": args.preprocess,
        "split": args.split if not args.sample_list else args.sample_list,
        "n": len(results),
        "exp_rate": exact / len(results),
        "mean_ter": float(np.mean([r["ter"] for r in results])),
        "mean_latency_s": float(np.mean([r["latency_s"] for r in results])),
        "max_latency_s": float(np.max([r["latency_s"] for r in results])),
        "wall_s": round(time.time() - started, 1),
    }
    print(json.dumps(summary, indent=2))
    (out.parent / "eval_pix2text_summary.json").write_text(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

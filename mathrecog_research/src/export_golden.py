"""Export golden vectors for the C++ recognizer (Phase 5.3).

Writes, for 20 samples:

  recognizer/tests/golden/case_NN.json   strokes + label + expected LaTeX + ids
  recognizer/tests/golden/case_NN.png    the rendered uint8 image (exact match)
  recognizer/tests/golden/vocab.txt      token id -> byte-level token string

The C++ test renders the strokes, compares the image byte-for-byte, then runs
the ONNX model and compares the decoded LaTeX.  Everything here is produced by
the same code path the evaluation used, so the numbers stay honest.

Usage: .venv/bin/python src/export_golden.py --split test --count 20
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

import numpy as np
import onnxruntime as ort
from PIL import Image
from tokenizers import Tokenizer

sys.path.insert(0, str(Path(__file__).parent))

from inkml import Ink, list_split, read_inkml  # noqa: E402
from preprocess_ref import preprocess  # noqa: E402
from render_df import render_field  # noqa: E402
from run_eval import greedy_decode  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
MODEL_DIR = ROOT / "models" / "pix2text-mfr-int8"
DATA_DIR = ROOT / "data" / "mathwriting-2024-excerpt"
OUT = ROOT.parent / "recognizer" / "tests" / "golden"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--split", default="test")
    ap.add_argument("--count", type=int, default=20)
    args = ap.parse_args()

    encoder = ort.InferenceSession(str(MODEL_DIR / "encoder_model.onnx"), providers=["CPUExecutionProvider"])
    decoder = ort.InferenceSession(str(MODEL_DIR / "decoder_model.onnx"), providers=["CPUExecutionProvider"])
    tok = Tokenizer.from_file(str(MODEL_DIR / "tokenizer.json"))

    OUT.mkdir(parents=True, exist_ok=True)
    files = list_split(DATA_DIR, args.split)[: args.count]

    cases = []
    for n, path in enumerate(files):
        ink = read_inkml(path)
        # The C++ side reads the rounded coordinates from JSON, so the golden
        # image must be rendered from the same rounded strokes.
        strokes = [
            [[round(float(x), 3), round(float(y), 3), round(float(t), 3)]
             for x, y, t in s.T]
            for s in ink.strokes
            if s.shape[1] >= 1
        ]
        rounded = Ink(
            strokes=[np.array(st, dtype=np.float64).T for st in strokes],
            annotations={"normalizedLabel": ink.label},
        )
        field = render_field(rounded)
        img = np.clip(field * 255.0 + 0.5, 0, 255).astype(np.uint8)
        Image.fromarray(img, mode="L").save(OUT / f"case_{n:02d}.png", optimize=True)

        ids = greedy_decode(encoder, decoder, preprocess(img), 96)
        latex = tok.decode(ids).strip()
        payload = {
            "id": path.stem,
            "label": ink.label,
            "expected_latex": latex,
            "expected_ids": [int(i) for i in ids],
            "image": f"case_{n:02d}.png",
            "strokes": strokes,
        }
        (OUT / f"case_{n:02d}.json").write_text(json.dumps(payload), encoding="utf-8")
        cases.append({"case": f"case_{n:02d}.json", "label": ink.label, "latex": latex})
        print(f"{n:02d} {len(strokes)} strokes -> {latex[:60]!r}", flush=True)

    (OUT / "cases.json").write_text(json.dumps(cases, indent=2), encoding="utf-8")

    # Token table: id, then the raw byte-level token (may contain spaces).
    vocab = tok.get_vocab()
    with (OUT / "vocab.txt").open("w", encoding="utf-8") as f:
        for token, idx in sorted(vocab.items(), key=lambda kv: kv[1]):
            f.write(f"{idx}\t{token}\n")
    print(f"wrote {len(cases)} cases and {len(vocab)} vocab entries to {OUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

"""Read isolated handwritten symbols with the shipped model.

The expression model fails on whole handwritten formulas, but the app also lets
people write one symbol at a time.  If the same checkpoint reads a single glyph
well, a layout + symbol hybrid can carry the handwriting feature without
training on a non-commercial corpus.

    .venv/bin/python src/eval_symbols.py --limit 300
"""

from __future__ import annotations

import argparse
import json
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))

from inkml import list_split, read_inkml  # noqa: E402
from normalize import normalize  # noqa: E402
from render import render_ink  # noqa: E402
from run_eval import DATA_DIR  # noqa: E402
from torch_mfr import build_model, greedy_torch, load_onnx_weights, tokenizer  # noqa: E402

MODEL_DIR = Path.home() / ".cache/infinit/mfr/breezedeus--pix2text-mfr"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--split", default="symbols")
    ap.add_argument("--limit", type=int, default=300)
    ap.add_argument("--out", default="")
    args = ap.parse_args()

    model = build_model()
    load_onnx_weights(model)
    model.eval()
    tok = tokenizer(MODEL_DIR)

    files = list_split(DATA_DIR, args.split)[: args.limit]
    rows = []
    for n, path in enumerate(files, 1):
        ink = read_inkml(path)
        pred = tok.decode(greedy_torch(model, tok, render_ink(ink))).strip()
        rows.append({
            "id": path.stem,
            "truth": ink.label,
            "pred": pred,
            "exact": normalize(pred) == normalize(ink.label),
        })
        if n % 25 == 0:
            hits = sum(r["exact"] for r in rows)
            print(f"{n}/{len(files)} exact={hits} ({hits/n:.0%})", flush=True)

    hits = sum(r["exact"] for r in rows)
    print(f"\nsymbols: n={len(rows)} exact={hits} ({hits/len(rows):.1%})")
    misses = Counter((r["truth"], r["pred"]) for r in rows if not r["exact"])
    print("top confusions (truth -> pred):")
    for (truth, pred), count in misses.most_common(10):
        print(f"  {count:3d}  {truth!r} -> {pred!r}")
    if args.out:
        Path(args.out).write_text(json.dumps(rows, indent=1))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

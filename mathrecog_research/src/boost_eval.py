"""Measure the recognition boosts: n-best search, parser rescoring, TTA.

The shipping recognizer returns a greedy first candidate plus beam alternatives.
This script answers three questions with numbers instead of intuition:

1. **How much is in the alternatives?**  Oracle top-k is the share of samples
   where any of the k candidates matches the label exactly.  If oracle top-3 is
   far above top-1, the UI's alternative chips are worth showing.
2. **Does the project's own converter help pick one?**  The LaTeX -> expression
   converter and the core parser can reject readings that are not valid
   formulas.  Rescoring prefers candidates that convert and parse, then the
   model score.
3. **Does test-time augmentation help?**  The same ink is rendered at several
   stroke widths; the candidates are merged and voted on.

Usage:
  .venv/bin/python src/boost_eval.py --sample-list reports/domain_slice.json
  .venv/bin/python src/boost_eval.py --sample-list reports/domain_slice.json \
      --tta-widths 2.5,3.0,3.5 --out reports/eval_boost_tta.jsonl
"""

from __future__ import annotations

import argparse
import ctypes
import json
import sys
import time
from collections import Counter
from pathlib import Path

import numpy as np
import onnxruntime as ort
from PIL import Image
from tokenizers import Tokenizer

sys.path.insert(0, str(Path(__file__).parent))

from inkml import read_inkml  # noqa: E402
from normalize import normalize, token_error_rate  # noqa: E402
from preprocess_ref import preprocess as preprocess_ref  # noqa: E402
from render_df import render_field  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
MODEL_DIR = ROOT / "models" / "pix2text-mfr-int8"
DATA_DIR = ROOT / "data" / "mathwriting-2024-excerpt"
CORE_LIB = ROOT.parent / "core" / "build" / "lib" / "libodecore.so"

START = 2
EOS = 2
MASKED = (0, 1, 3, 4)


class Converter:
    """libodecore's LaTeX converter and parser, through the C ABI."""

    def __init__(self, path: Path):
        self.lib = ctypes.CDLL(str(path))
        self.lib.ode_solve.argtypes = [ctypes.c_char_p]
        self.lib.ode_solve.restype = ctypes.c_void_p
        self.lib.ode_free.argtypes = [ctypes.c_void_p]
        self.lib.ode_free.restype = None

    def call(self, request: dict) -> dict:
        raw = self.lib.ode_solve(json.dumps(request).encode("utf-8"))
        if not raw:
            return {}
        try:
            text = ctypes.string_at(raw).decode("utf-8", "replace")
        finally:
            self.lib.ode_free(raw)
        try:
            return json.loads(text)
        except json.JSONDecodeError:
            return {}

    def usable(self, latex: str) -> tuple[bool, str]:
        """(converts and parses, expression) for one LaTeX reading."""
        converted = self.call({"mode": "latex", "input": latex})
        if converted.get("ok") is not True:
            return False, ""
        expr = converted.get("expr") or ""
        if not expr:
            return False, ""
        parsed = self.call({"mode": "parse", "input": expr})
        return parsed.get("ok") is True, expr


def log_softmax(row: np.ndarray) -> np.ndarray:
    row = row.astype(np.float64)
    row = row - row.max()
    return row - np.log(np.exp(row).sum())


def greedy(encoder, decoder, pixels: np.ndarray,
           budget: int) -> tuple[list[int], float]:
    """Greedy decode with its mean token log-probability, for comparability."""
    hidden = encoder.run(None, {"pixel_values": pixels})[0]
    ids = [START]
    total = 0.0
    for _ in range(budget):
        logits = decoder.run(
            None,
            {
                "input_ids": np.array([ids], dtype=np.int64),
                "encoder_hidden_states": hidden,
            },
        )[0]
        row = log_softmax(logits[0, -1])
        nxt = int(logits[0, -1].argmax())
        if nxt == EOS:
            break
        total += float(row[nxt])
        ids.append(nxt)
    return ids[1:], total / max(1, len(ids) - 1)


def beam(encoder, decoder, pixels: np.ndarray, width: int,
         budget: int) -> list[tuple[list[int], float]]:
    """Beam search that reuses one encoder pass; returns (ids, mean logp)."""
    hidden = encoder.run(None, {"pixel_values": pixels})[0]
    beams: list[tuple[list[int], float]] = [([START], 0.0)]
    done: list[tuple[list[int], float]] = []
    for _ in range(budget):
        if not beams:
            break
        rows = np.array([b[0] for b in beams], dtype=np.int64)
        enc = np.repeat(hidden, len(beams), axis=0)
        logits = decoder.run(
            None, {"input_ids": rows, "encoder_hidden_states": enc}
        )[0]
        expanded: list[tuple[list[int], float]] = []
        for i, (seq, score) in enumerate(beams):
            row = log_softmax(logits[i, -1])
            for token in MASKED:
                row[token] = -np.inf
            keep = np.argpartition(row, -width)[-width:]
            for token in keep:
                expanded.append((seq + [int(token)], score + float(row[token])))
        expanded.sort(key=lambda c: c[1] / max(1, len(c[0]) - 1), reverse=True)
        beams = []
        for seq, score in expanded:
            if seq[-1] == EOS:
                done.append((seq, score))
            elif len(beams) < width:
                beams.append((seq, score))
            if len(beams) >= width:
                break
    for seq, score in beams:
        done.append((seq, score))
    # Mean log-probability: longer readings are not punished just for being long.
    ranked = sorted(done, key=lambda c: c[1] / max(1, len(c[0]) - 1), reverse=True)
    return ranked


def decode_ids(tok: Tokenizer, ids: list[int]) -> str:
    return tok.decode([i for i in ids if i not in (START, EOS)]).strip()


def dedupe(candidates: list[dict]) -> list[dict]:
    seen: dict[str, dict] = {}
    for c in candidates:
        key = normalize(c["latex"])
        if key not in seen or c["score"] > seen[key]["score"]:
            seen[key] = c
    return sorted(seen.values(), key=lambda c: c["score"], reverse=True)


def vote(candidates: list[dict]) -> dict:
    counts = Counter(normalize(c["latex"]) for c in candidates)
    best_key, _ = counts.most_common(1)[0]
    for c in candidates:
        if normalize(c["latex"]) == best_key:
            return c
    return candidates[0]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--sample-list", default=str(ROOT / "reports" / "domain_slice.json"))
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--model-dir", default=str(MODEL_DIR))
    ap.add_argument("--beam", type=int, default=3)
    ap.add_argument("--max-new-tokens", type=int, default=96)
    ap.add_argument("--target-height", type=int, default=128)
    ap.add_argument("--tta-widths", default="3.0",
                    help="comma separated stroke widths; more than one enables TTA")
    ap.add_argument("--out", default=str(ROOT / "reports" / "eval_boost.jsonl"))
    ap.add_argument("--tag", default="pix2text-mfr-int8-boost")
    args = ap.parse_args()

    widths = [float(w) for w in args.tta_widths.split(",") if w.strip()]
    model_dir = Path(args.model_dir)
    encoder = ort.InferenceSession(
        str(model_dir / "encoder_model.onnx"), providers=["CPUExecutionProvider"]
    )
    decoder = ort.InferenceSession(
        str(model_dir / "decoder_model.onnx"), providers=["CPUExecutionProvider"]
    )
    tok = Tokenizer.from_file(str(model_dir / "tokenizer.json"))
    conv = Converter(CORE_LIB)

    payload = json.loads(Path(args.sample_list).read_text())
    files = [
        DATA_DIR / s.get("split", "test") / (s["id"] + ".inkml")
        for s in payload["samples"]
    ]
    if args.limit:
        files = files[: args.limit]

    results = []
    started = time.time()
    for n, path in enumerate(files, 1):
        ink = read_inkml(path)
        truth = ink.label
        candidates: list[dict] = []
        t0 = time.time()
        for width in widths:
            field = render_field(ink, target_height=args.target_height,
                                 stroke_width=width)
            img = Image.fromarray(
                np.clip(field * 255.0 + 0.5, 0, 255).astype(np.uint8), mode="L"
            )
            pixels = preprocess_ref(np.asarray(img, dtype=np.uint8))
            if not candidates:
                greedy_ids, greedy_score = greedy(
                    encoder, decoder, pixels, args.max_new_tokens
                )
                candidates.append({
                    "latex": decode_ids(tok, greedy_ids),
                    "score": greedy_score,
                    "source": "greedy",
                })
            for ids, score in beam(encoder, decoder, pixels, args.beam,
                                   args.max_new_tokens):
                candidates.append({
                    "latex": decode_ids(tok, ids),
                    "score": score,
                    "source": f"beam@{width:g}",
                })
        latency = time.time() - t0

        merged = dedupe(candidates)
        greedy_latex = candidates[0]["latex"]

        # Parser rescoring.  The greedy reading is candidate 0 in the app, so it
        # stays unless the converter rejects it and an alternative is usable.
        # Model scores of different lengths are not comparable enough to rerank
        # on their own, and the app never does that either.
        rescored = []
        for c in merged:
            ok, expr = conv.usable(c["latex"])
            rescored.append({**c, "parses": ok, "expr": expr})
        greedy_entry = next(
            (c for c in rescored if normalize(c["latex"]) == normalize(greedy_latex)),
            {"latex": greedy_latex, "parses": False, "expr": "", "source": "greedy"},
        )
        alternatives = [c for c in rescored if c["parses"]
                        and normalize(c["latex"]) != normalize(greedy_latex)]
        if greedy_entry["parses"]:
            reranked = greedy_entry
        elif alternatives:
            reranked = alternatives[0]
        else:
            reranked = greedy_entry

        # The plan's rule: prefer the highest-scoring candidate the parser
        # accepts, greedy or not.
        usable_all = [c for c in rescored if c["parses"]]
        parser_first = (usable_all or rescored)[0]

        top = [c["latex"] for c in merged[: args.beam]]
        voted = vote(merged[: args.beam]) if len(widths) > 1 else merged[0]

        results.append({
            "id": path.stem,
            "truth": truth,
            "greedy": greedy_latex,
            "greedy_exact": normalize(greedy_latex) == normalize(truth),
            "top": top,
            "oracle": any(normalize(c) == normalize(truth) for c in top),
            "reranked": reranked["latex"],
            "reranked_exact": normalize(reranked["latex"]) == normalize(truth),
            "parser_first": parser_first["latex"],
            "parser_first_exact":
                normalize(parser_first["latex"]) == normalize(truth),
            "voted": voted["latex"],
            "voted_exact": normalize(voted["latex"]) == normalize(truth),
            "converter_ok": any(c["parses"] for c in rescored),
            "ter": token_error_rate(normalize(reranked["latex"]), normalize(truth)),
            "latency_s": round(latency, 3),
        })
        if n % 10 == 0:
            done = len(results)
            print(
                f"{n}/{len(files)} greedy={sum(r['greedy_exact'] for r in results)}/{done} "
                f"oracle@{args.beam}={sum(r['oracle'] for r in results)}/{done} "
                f"rerank={sum(r['reranked_exact'] for r in results)}/{done}",
                flush=True,
            )

    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(
        "\n".join(json.dumps(r, ensure_ascii=False) for r in results) + "\n"
    )

    n = len(results)
    summary = {
        "tag": args.tag,
        "samples": args.sample_list,
        "n": n,
        "tta_widths": widths,
        "beam": args.beam,
        "greedy_exp_rate": sum(r["greedy_exact"] for r in results) / n,
        "oracle_top_k": sum(r["oracle"] for r in results) / n,
        "reranked_exp_rate": sum(r["reranked_exact"] for r in results) / n,
        "parser_first_exp_rate":
            sum(r["parser_first_exact"] for r in results) / n,
        "voted_exp_rate": sum(r["voted_exact"] for r in results) / n,
        "converter_usable_rate": sum(r["converter_ok"] for r in results) / n,
        "mean_ter": float(np.mean([r["ter"] for r in results])),
        "mean_latency_s": float(np.mean([r["latency_s"] for r in results])),
        "wall_s": round(time.time() - started, 1),
    }
    print(json.dumps(summary, indent=2))
    (out.parent / f"{out.stem}_summary.json").write_text(
        json.dumps(summary, indent=2)
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

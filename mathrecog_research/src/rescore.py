"""Recompute ExpRate/TER from stored predictions (no inference).

Keeps the stored JSONL files intact and writes corrected summaries, so the
numbers in the reports always come from one code path.
"""

from __future__ import annotations

import json
from pathlib import Path

import numpy as np

from normalize import edit_distance, normalize, token_error_rate, tokenize

REPORTS = Path(__file__).resolve().parent.parent / "reports"

RUNS = {
    "eval_pix2text.jsonl": "eval_pix2text_summary.json",
    "eval_pix2text_train.jsonl": "eval_pix2text_train_summary.json",
    "control_printed.jsonl": "control_printed_summary.json",
}


def main() -> None:
    for src, dst in RUNS.items():
        path = REPORTS / src
        rows = [json.loads(line) for line in path.read_text().splitlines() if line.strip()]
        for r in rows:
            r["exact"] = normalize(r["pred"]) == normalize(r["truth"])
            truth_tokens = normalize(r["truth"])
            pred_tokens = normalize(r["pred"])
            dist = edit_distance(tokenize(pred_tokens), tokenize(truth_tokens))
            r["dist"] = dist
            r["ter"] = token_error_rate(pred_tokens, truth_tokens)
        exact = sum(r["exact"] for r in rows)
        summary = {
            "source": src,
            "n": len(rows),
            "exp_rate": exact / len(rows),
            "within_1_token": sum(r["dist"] <= 1 for r in rows) / len(rows),
            "mean_ter": float(np.mean([r["ter"] for r in rows])),
            "median_ter": float(np.median([r["ter"] for r in rows])),
            "mean_latency_s": float(np.mean([r["latency_s"] for r in rows])) if "latency_s" in rows[0] else None,
        }
        (REPORTS / dst).write_text(json.dumps(summary, indent=2))
        print(json.dumps(summary))


if __name__ == "__main__":
    main()

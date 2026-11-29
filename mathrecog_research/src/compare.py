"""Print one comparison table from every measured summary in reports/."""

from __future__ import annotations

import json
from pathlib import Path

REPORTS = Path(__file__).resolve().parent.parent / "reports"

LABELS = {
    "eval_pix2text_summary.json": "pix2text-mfr / handwritten test",
    "eval_pix2text_train_summary.json": "pix2text-mfr / handwritten train",
    "control_printed_summary.json": "pix2text-mfr / printed control",
    "eval_posformer_test_summary.json": "PosFormer / handwritten test",
    "eval_posformer_train_summary.json": "PosFormer / handwritten train",
}


def main() -> None:
    print("| Run | n | ExpRate | ≤1 token | mean TER | latency |")
    print("|---|---:|---:|---:|---:|---:|")
    for name, label in LABELS.items():
        path = REPORTS / name
        if not path.exists():
            continue
        d = json.loads(path.read_text())
        lat = d.get("mean_latency_s")
        print(
            f"| {label} | {d['n']} | {d['exp_rate']:.0%} | "
            f"{d.get('within_1_token', 0):.0%} | {d['mean_ter']:.3f} | "
            f"{'—' if lat is None else f'{lat:.2f} s'} |"
        )


if __name__ == "__main__":
    main()

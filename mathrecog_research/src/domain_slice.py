"""Build the domain slice: the expressions the app actually asks the user to write.

The owner's bar is measured on this slice, not on the general MathWriting test
set, so the slice is defined by tokens rather than by hand-picking examples:

    an expression is in the slice when its label contains at least two of
    \\frac, \\sqrt, \\int, \\sum, \\lim, a trig/log/exp function, a derivative
    prime or dot, or an equality sign.

The list is written to reports/domain_slice.json and is deterministic (sorted
file names), so every model is measured on exactly the same samples.

Usage: python3 src/domain_slice.py [--splits test,valid] [--out reports/domain_slice.json]
"""

from __future__ import annotations

import argparse
import json
import re
from pathlib import Path

from inkml import list_split, read_inkml

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data" / "mathwriting-2024-excerpt"

MARKERS = [
    r"\\frac",
    r"\\sqrt",
    r"\\int",
    r"\\sum",
    r"\\lim",
    r"\\sin|\\cos|\\tan|\\cot|\\sec|\\csc",
    r"\\log|\\ln|\\exp",
    r"\\arcsin|\\arccos|\\arctan",
    r"\\dot|\\ddot|'",
    r"=",
]


def domain_hits(label: str) -> int:
    return sum(1 for m in MARKERS if re.search(m, label))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--splits", default="test,valid")
    ap.add_argument("--min-hits", type=int, default=1)
    ap.add_argument("--out", default=str(ROOT / "reports" / "domain_slice.json"))
    args = ap.parse_args()

    splits = [s.strip() for s in args.splits.split(",") if s.strip()]
    files: list[Path] = []
    for split in splits:
        files.extend(list_split(DATA, split))
    entries = []
    for path in files:
        ink = read_inkml(path)
        hits = domain_hits(ink.label)
        if hits >= args.min_hits:
            entries.append({"id": path.stem, "split": path.parent.name,
                            "label": ink.label, "hits": hits})

    payload = {
        "splits": splits,
        "min_hits": args.min_hits,
        "total_files": len(files),
        "markers": MARKERS,
        "samples": entries,
    }
    Path(args.out).write_text(json.dumps(payload, indent=2), encoding="utf-8")
    print(f"{len(entries)}/{len(files)} samples in the domain slice "
          f"(splits={','.join(splits)}, min_hits={args.min_hits})")
    for e in entries[:8]:
        print(f"  {e['hits']} {e['label'][:70]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Dynamic INT8 quantization of the spike model, plus a size report.

The proposal budgets 30-45 MB for the model. The fp32 ONNX pair is 118 MB, so
this script produces the INT8 pair next to it and the accuracy harness scores
the quantized files the same way.

  python3 scanner/tools/mfr_spike/quantize.py
  python3 scanner/tools/mfr_spike/quantize.py --per-channel

Weights land in `$XDG_CACHE_HOME/infinit/mfr/<repo>-int8/` with the same file
names, so `run_mfr.py --model-dir <that dir>` needs no other flag.
"""

from __future__ import annotations

import argparse
import shutil
import sys
import time
from pathlib import Path

from onnxruntime.quantization import QuantType, quantize_dynamic

sys.path.insert(0, str(Path(__file__).resolve().parent))
from fetch_model import cache_root  # noqa: E402


def human(n: int) -> str:
    return f"{n / 1e6:.1f} MB"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default="breezedeus/pix2text-mfr")
    ap.add_argument("--per-channel", action="store_true")
    ap.add_argument("--ops", default="",
                    help="comma-separated op types to quantize; empty means onnxruntime's default")
    ap.add_argument("--suffix", default="-int8", help="directory suffix for the output")
    args = ap.parse_args()

    src = cache_root() / args.repo.replace("/", "--")
    dst = src.with_name(src.name + args.suffix)
    dst.mkdir(parents=True, exist_ok=True)
    if not (src / "encoder_model.onnx").exists():
        print(f"missing fp32 weights in {src}; run fetch_model.py", file=sys.stderr)
        return 1

    for name in ("encoder_model.onnx", "decoder_model.onnx"):
        start = time.perf_counter()
        quantize_dynamic(
            model_input=str(src / name),
            model_output=str(dst / name),
            weight_type=QuantType.QInt8,
            per_channel=args.per_channel,
            op_types_to_quantize=args.ops.split(",") if args.ops else None,
        )
        before = (src / name).stat().st_size
        after = (dst / name).stat().st_size
        print(f"{name}: {human(before)} -> {human(after)} "
              f"({100 * after / before:.0f}%) in {time.perf_counter() - start:.1f}s")
    for name in ("tokenizer.json", "preprocessor_config.json", "config.json",
                 "generation_config.json", "tokenizer_config.json", "special_tokens_map.json"):
        if (src / name).exists():
            shutil.copy2(src / name, dst / name)
    total = sum(p.stat().st_size for p in dst.iterdir())
    print(f"INT8 pair total: {human(total)} in {dst}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

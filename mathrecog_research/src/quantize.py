"""Dynamic int8 quantization of the pix2text-mfr ONNX pair.

Writes models/pix2text-mfr-int8/ with the same file names so run_eval.py can
load either directory. Reports sizes; accuracy is measured separately by
running the eval harness against the quantized directory.
"""

from __future__ import annotations

import sys
from pathlib import Path

from onnxruntime.quantization import QuantType, quantize_dynamic

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "models" / "pix2text-mfr"
DST = ROOT / "models" / "pix2text-mfr-int8"


def main() -> int:
    DST.mkdir(parents=True, exist_ok=True)
    for name in ("encoder_model.onnx", "decoder_model.onnx"):
        src = SRC / name
        dst = DST / name
        quantize_dynamic(
            model_input=str(src),
            model_output=str(dst),
            weight_type=QuantType.QInt8,
            per_channel=False,
            reduce_range=False,
        )
        print(f"{name}: {src.stat().st_size / 1e6:.1f} MB -> {dst.stat().st_size / 1e6:.1f} MB")
    # Tokenizer and configs are architecture, not weights: copy them unchanged.
    for name in ("tokenizer.json", "config.json", "generation_config.json"):
        src = SRC / name
        if src.exists():
            (DST / name).write_bytes(src.read_bytes())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

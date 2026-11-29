"""Run PosFormer (CROHME checkpoint) on the same rendered MathWriting inks.

PosFormer is a LightningModule and its package imports pytorch_lightning at
module level. We do not need a trainer, so a minimal shim is registered before
the import: LightningModule -> torch.nn.Module.
"""

from __future__ import annotations

import json
import sys
import time
import types
from pathlib import Path

import numpy as np
import torch
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
VENDOR = ROOT / "vendor" / "PosFormer"
sys.path.insert(0, str(VENDOR))
sys.path.insert(0, str(HERE))

# --- pytorch_lightning shim (must exist before importing Pos_Former) ---------
if "pytorch_lightning" not in sys.modules:
    class _LightningModule(torch.nn.Module):
        """Only the pieces the model actually uses: `.device` and Module."""

        @property
        def device(self) -> torch.device:
            try:
                return next(self.parameters()).device
            except StopIteration:
                return torch.device("cpu")

    pl = types.ModuleType("pytorch_lightning")
    pl.LightningModule = _LightningModule
    pl.LightningDataModule = object
    sys.modules["pytorch_lightning"] = pl

from Pos_Former.model.posformer import PosFormer  # noqa: E402
from Pos_Former.datamodule import vocab  # noqa: E402

from inkml import list_split, read_inkml  # noqa: E402
from normalize import normalize, token_error_rate  # noqa: E402
from render import render_ink  # noqa: E402

DATA_DIR = ROOT / "data" / "mathwriting-2024-excerpt"
MODEL_DIR = ROOT / "models" / "posformer"
CONFIG = json.loads((MODEL_DIR / "config.json").read_text())

H_LO, H_HI, W_LO, W_HI = 16, 256, 16, 1024


def fit_limits(img: Image.Image) -> Image.Image:
    """ScaleToLimitRange from the reference implementation, in PIL."""
    w, h = img.size
    scale = min(H_HI / h, W_HI / w)
    if scale < 1.0:
        return img.resize((max(1, int(w * scale)), max(1, int(h * scale))), Image.BILINEAR)
    scale = max(H_LO / h, W_LO / w)
    if scale > 1.0:
        return img.resize((max(1, int(w * scale)), max(1, int(h * scale))), Image.BILINEAR)
    return img


def to_batch(img: Image.Image) -> tuple[torch.Tensor, torch.Tensor]:
    img = fit_limits(img.convert("L"))
    # The CROHME checkpoint was trained on inverted images (white ink on a
    # black background); the shared renderer keeps the conventional polarity.
    arr = 1.0 - np.asarray(img, dtype=np.float32) / 255.0
    x = torch.from_numpy(arr)[None, None, :, :]
    mask = torch.zeros((1, arr.shape[0], arr.shape[1]), dtype=torch.bool)
    return x, mask


def load_model() -> PosFormer:
    model = PosFormer(
        d_model=CONFIG["d_model"],
        growth_rate=CONFIG["growth_rate"],
        num_layers=CONFIG["num_layers"],
        nhead=CONFIG["nhead"],
        num_decoder_layers=CONFIG["num_decoder_layers"],
        dim_feedforward=CONFIG["dim_feedforward"],
        dropout=CONFIG["dropout"],
        dc=CONFIG["dc"],
        cross_coverage=CONFIG["cross_coverage"],
        self_coverage=CONFIG["self_coverage"],
    )
    state = torch.load(MODEL_DIR / "pytorch_model.bin", map_location="cpu", weights_only=True)
    for prefix in ("model.", "module."):
        if state and all(k.startswith(prefix) for k in state):
            state = {k[len(prefix):]: v for k, v in state.items()}
    missing, unexpected = model.load_state_dict(state, strict=False)
    print(f"load_state_dict: {len(missing)} missing, {len(unexpected)} unexpected")
    if len(missing) > 5:
        print("  first missing:", missing[:5])
    model.eval()
    return model


def main() -> int:
    split = sys.argv[1] if len(sys.argv) > 1 else "test"
    limit = int(sys.argv[2]) if len(sys.argv) > 2 else 100
    beam = int(sys.argv[3]) if len(sys.argv) > 3 else 3

    model = load_model()
    files = list_split(DATA_DIR, split)[:limit]
    rows = []
    started = time.time()
    with torch.inference_mode():
        for n, path in enumerate(files, 1):
            ink = read_inkml(path)
            x, mask = to_batch(render_ink(ink))
            t0 = time.time()
            hyps = model.beam_search(
                x, mask,
                beam_size=beam,
                max_len=CONFIG["max_len"],
                alpha=CONFIG["alpha"],
                early_stopping=CONFIG["early_stopping"],
                temperature=CONFIG["temperature"],
            )
            latency = time.time() - t0
            pred = "".join(vocab.indices2words(hyps[0].seq)).replace("<sos>", "").replace("<eos>", "").replace("<pad>", "")
            truth = ink.label
            rows.append({
                "id": path.stem,
                "truth": truth,
                "pred": pred,
                "exact": normalize(pred) == normalize(truth),
                "latency_s": round(latency, 3),
            })
            if n % 10 == 0:
                print(f"{n}/{len(files)} exact={sum(r['exact'] for r in rows)} "
                      f"mean_latency={np.mean([r['latency_s'] for r in rows]):.2f}s", flush=True)

    exact = sum(r["exact"] for r in rows)
    summary = {
        "model": "PosFormer (CROHME)",
        "split": split,
        "n": len(rows),
        "beam": beam,
        "exp_rate": exact / len(rows),
        "mean_latency_s": float(np.mean([r["latency_s"] for r in rows])),
        "wall_s": round(time.time() - started, 1),
    }
    stem = f"eval_posformer_{split}_beam{beam}"
    out = ROOT / "reports" / f"{stem}.jsonl"
    out.write_text("\n".join(json.dumps(r, ensure_ascii=False) for r in rows) + "\n")
    (ROOT / "reports" / f"{stem}_summary.json").write_text(json.dumps(summary, indent=2))
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

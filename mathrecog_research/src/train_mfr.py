"""Fine-tune pix2text-mfr on in-domain ink (teacher forcing, CPU or GPU).

The model is rebuilt from the published ONNX weights (`torch_mfr.py`), so the
fine-tuned graph is the one the app ships.  Labels come from InkML
`normalizedLabel`; the decoder is trained with `decoder_start_token_id` in
front and `eos_token_id` at the end.

    .venv/bin/python src/train_mfr.py --smoke --epochs 3 --max-minutes 10

`--smoke` trains on the `train` split only and evaluates the `test` split, which
overfits on purpose: it proves the loop learns and reports CPU speed.
"""

from __future__ import annotations

import argparse
import json
import sys
import time
from pathlib import Path

import numpy as np
import torch
import torch.nn.functional as F

sys.path.insert(0, str(Path(__file__).parent))

from inkml import list_split, read_inkml  # noqa: E402
from corpus import CorpusSample, sample_image, usable_samples  # noqa: E402
from normalize import normalize  # noqa: E402
from render import render_ink  # noqa: E402
from run_eval import DATA_DIR  # noqa: E402
from torch_mfr import build_model, load_onnx_weights, tokenizer, pixels_for  # noqa: E402

MODEL_DIR = Path.home() / ".cache/infinit/mfr/breezedeus--pix2text-mfr"


class InkDataset:
    def __init__(self, split: str, tok, limit: int | None = None):
        self.files = list_split(DATA_DIR, split)
        if limit:
            self.files = self.files[:limit]
        self.tok = tok
        self.labels = []
        for path in self.files:
            self.labels.append(tok.encode(read_inkml(path).label, add_special_tokens=False).ids)

    def __len__(self) -> int:
        return len(self.files)

    def __getitem__(self, index: int):
        path = self.files[index]
        ink = read_inkml(path)
        return pixels_for(render_ink(ink))[0], self.labels[index], ink.label


class CorpusDataset:
    """The app's own confirmed samples, rasterised back to board images."""

    def __init__(self, path: str | Path, tok, limit: int | None = None):
        self.samples = usable_samples(path)
        if limit:
            self.samples = self.samples[:limit]
        self.tok = tok
        self.labels = [
            tok.encode(sample.latex, add_special_tokens=False).ids
            for sample in self.samples
        ]

    def __len__(self) -> int:
        return len(self.samples)

    def __getitem__(self, index: int):
        sample = self.samples[index]
        return pixels_for(sample_image(sample))[0], self.labels[index], sample.latex


def collate(batch, pad_id: int = 1, start_id: int = 2, eos_id: int = 2):
    pixels = torch.stack([b[0] for b in batch])
    seqs = [[start_id] + b[1] + [eos_id] for b in batch]
    width = max(len(s) - 1 for s in seqs)
    input_ids = torch.full((len(seqs), width), pad_id, dtype=torch.long)
    labels = torch.full((len(seqs), width), -100, dtype=torch.long)
    for row, seq in enumerate(seqs):
        input_ids[row, : len(seq) - 1] = torch.tensor(seq[:-1])
        labels[row, : len(seq) - 1] = torch.tensor(seq[1:])
    return pixels, input_ids, labels


def evaluate(model, tok, split: str, limit: int) -> dict:
    from torch_mfr import greedy_torch

    files = list_split(DATA_DIR, split)[:limit]
    exact = 0
    preds = []
    for path in files:
        ink = read_inkml(path)
        ids = greedy_torch(model, tok, render_ink(ink))
        pred = tok.decode(ids).strip()
        ok = normalize(pred) == normalize(ink.label)
        exact += ok
        preds.append({"id": path.stem, "pred": pred, "truth": ink.label, "exact": ok})
    return {"split": split, "n": len(files), "exp_rate": exact / max(1, len(files)), "preds": preds}


def evaluate_corpus(model, tok, path: str, limit: int) -> dict:
    from torch_mfr import greedy_torch

    samples = usable_samples(path)[:limit]
    exact = 0
    preds = []
    for index, sample in enumerate(samples):
        ids = greedy_torch(model, tok, sample_image(sample))
        pred = tok.decode(ids).strip()
        ok = normalize(pred) == normalize(sample.latex)
        exact += ok
        preds.append(
            {
                "id": f"corpus-{index}",
                "pred": pred,
                "truth": sample.latex,
                "expression": sample.expression,
                "edited": sample.edited,
                "exact": ok,
            }
        )
    return {
        "split": f"corpus:{path}",
        "n": len(samples),
        "exp_rate": exact / max(1, len(samples)),
        "preds": preds,
    }


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--train-split", default="train")
    ap.add_argument("--eval-split", default="test")
    ap.add_argument("--corpus", default="",
                    help="train on the app's exported samples.jsonl instead of a split")
    ap.add_argument("--eval-corpus", default="",
                    help="evaluate on this samples.jsonl (held out from --corpus)")
    ap.add_argument("--limit", type=int, default=100, help="training inks")
    ap.add_argument("--eval-limit", type=int, default=20)
    ap.add_argument("--epochs", type=int, default=3)
    ap.add_argument("--batch", type=int, default=2)
    ap.add_argument("--lr", type=float, default=5e-5)
    ap.add_argument("--smoke", action="store_true")
    ap.add_argument("--max-minutes", type=float, default=0.0)
    ap.add_argument("--freeze-encoder", action="store_true",
                    help="train the decoder only (small corpora forget less)")
    ap.add_argument("--eval-each-epoch", action="store_true",
                    help="score the eval split every epoch and keep the best weights")
    ap.add_argument("--save", default="", help="path for the best weights")
    ap.add_argument("--out", default="")
    args = ap.parse_args()

    torch.set_num_threads(max(1, min(12, torch.get_num_threads())))
    model = build_model()
    missing, unexpected = load_onnx_weights(model)
    if missing or unexpected:
        print(f"weight mapping problem: missing={missing} unexpected={unexpected}")
        return 2
    tok = tokenizer(MODEL_DIR)

    if args.freeze_encoder:
        model.encoder.requires_grad_(False)
    params = [p for p in model.parameters() if p.requires_grad]
    print(f"trainable params: {sum(p.numel() for p in params)/1e6:.1f}M")

    train_set = (
        CorpusDataset(args.corpus, tok, args.limit)
        if args.corpus
        else InkDataset(args.train_split, tok, args.limit)
    )
    print(f"train samples: {len(train_set)}, eval samples: {args.eval_limit}")

    def run_eval() -> dict:
        if args.eval_corpus:
            return evaluate_corpus(model, tok, args.eval_corpus, args.eval_limit)
        return evaluate(model, tok, args.eval_split, args.eval_limit)

    before = run_eval()
    print(f"before: ExpRate {before['exp_rate']:.2%} on {before['n']}")
    best = {"exp_rate": -1.0, "epoch": 0, "state": None}

    model.train()
    optim = torch.optim.AdamW(params, lr=args.lr, weight_decay=0.01)
    order = np.arange(len(train_set))
    steps_per_epoch = max(1, len(train_set) // args.batch)
    total_steps = steps_per_epoch * args.epochs
    warmup = max(1, min(100, total_steps // 10))
    sched = torch.optim.lr_scheduler.LambdaLR(
        optim, lambda s: min(1.0, (s + 1) / warmup) * max(0.0, 1 - s / max(1, total_steps))
    )

    started = time.time()
    step = 0
    for epoch in range(args.epochs):
        np.random.shuffle(order)
        running = 0.0
        seen = 0
        for start in range(0, len(order) - args.batch + 1, args.batch):
            if args.max_minutes and (time.time() - started) / 60 > args.max_minutes:
                break
            batch = [train_set[int(i)] for i in order[start : start + args.batch]]
            pixels, input_ids, labels = collate(batch)
            if args.freeze_encoder:
                with torch.no_grad():
                    hidden = model.encoder(pixel_values=pixels).last_hidden_state
            else:
                hidden = model.encoder(pixel_values=pixels).last_hidden_state
            logits = model.decoder(input_ids=input_ids, encoder_hidden_states=hidden).logits
            loss = F.cross_entropy(logits.reshape(-1, logits.shape[-1]), labels.reshape(-1),
                                   ignore_index=-100)
            optim.zero_grad(set_to_none=True)
            loss.backward()
            torch.nn.utils.clip_grad_norm_(params, 1.0)
            optim.step()
            sched.step()
            step += 1
            running += float(loss.detach())
            seen += 1
            if step % 10 == 0:
                elapsed = time.time() - started
                print(f"epoch {epoch+1} step {step}/{total_steps} loss {running/seen:.3f} "
                      f"{elapsed/step:.2f}s/step", flush=True)
        print(f"epoch {epoch+1} mean loss {running/max(1,seen):.4f}", flush=True)
        if args.eval_each_epoch:
            model.eval()
            probe = run_eval()
            print(f"epoch {epoch+1} eval ExpRate {probe['exp_rate']:.2%}", flush=True)
            if probe["exp_rate"] > best["exp_rate"]:
                best = {"exp_rate": probe["exp_rate"], "epoch": epoch + 1,
                        "state": {k: v.detach().clone() for k, v in model.state_dict().items()}}
                print(f"  new best at epoch {epoch+1}", flush=True)
            model.train()
        if args.max_minutes and (time.time() - started) / 60 > args.max_minutes:
            print("time budget reached")
            break

    if best["state"] is not None:
        model.load_state_dict(best["state"])
        print(f"restored best weights (epoch {best['epoch']}, {best['exp_rate']:.2%})")
        if args.save:
            torch.save(best["state"], args.save)
            print(f"saved {args.save}")

    model.eval()
    after = run_eval()
    print(f"after: ExpRate {after['exp_rate']:.2%} on {after['n']} (was {before['exp_rate']:.2%})")
    for row in after["preds"][:5]:
        print(("OK  " if row["exact"] else "ERR ") + row["id"], "| pred:", row["pred"][:70])

    if args.out:
        Path(args.out).write_text(json.dumps({"before": before, "after": after}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

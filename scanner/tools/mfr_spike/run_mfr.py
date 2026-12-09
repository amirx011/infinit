#!/usr/bin/env python3
"""Accuracy spike for scanner-v2: run a formula-recognition ONNX model over
our own labelled images and report how well it does before anything is
replaced.

The classical pipeline scores 12/12 exact on `scanner/dataset` (see
`scanner/dataset/metrics.md`). This script answers one question: does an
off-the-shelf vision-encoder/decoder model beat that, on the same images,
with the same ground truth?

  python3 scanner/tools/mfr_spike/run_mfr.py
  python3 scanner/tools/mfr_spike/run_mfr.py --limit 4 --beam 1
  python3 scanner/tools/mfr_spike/run_mfr.py --json /tmp/mfr.json

The weights come from `fetch_model.py`; nothing here is shipped or wired into
the app. Preprocessing follows the model's own `preprocessor_config.json`
(DeiT processor: squash-resize to 384x384, rescale 1/255, mean/std 0.5).
"""

from __future__ import annotations

import argparse
import json
import math
import re
import statistics
import sys
import time
from pathlib import Path

import numpy as np
import onnxruntime as ort
from PIL import Image
from tokenizers import Tokenizer

REPO_ROOT = Path(__file__).resolve().parents[3]
DEFAULT_MANIFEST = REPO_ROOT / "scanner" / "dataset" / "manifest.json"


def cache_dir(repo: str = "breezedeus/pix2text-mfr") -> Path:
    import os

    base = os.environ.get("XDG_CACHE_HOME") or (Path.home() / ".cache")
    return Path(base) / "infinit" / "mfr" / repo.replace("/", "--")


def load_config(model_dir: Path) -> tuple[dict, dict, dict]:
    pre = json.loads((model_dir / "preprocessor_config.json").read_text())
    gen = json.loads((model_dir / "generation_config.json").read_text())
    cfg = json.loads((model_dir / "config.json").read_text())
    return pre, gen, cfg


class MfrRunner:
    def __init__(self, model_dir: Path, threads: int = 4) -> None:
        opts = ort.SessionOptions()
        opts.intra_op_num_threads = threads
        opts.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_ALL
        providers = ["CPUExecutionProvider"]
        self.enc = ort.InferenceSession(str(model_dir / "encoder_model.onnx"), opts, providers)
        self.dec = ort.InferenceSession(str(model_dir / "decoder_model.onnx"), opts, providers)
        self.pre, self.gen, self.cfg = load_config(model_dir)
        self.tok = Tokenizer.from_file(str(model_dir / "tokenizer.json"))

        self.enc_input = self.enc.get_inputs()[0].name
        self.dec_inputs = [i.name for i in self.dec.get_inputs()]
        if "input_ids" not in self.dec_inputs or "encoder_hidden_states" not in self.dec_inputs:
            raise SystemExit(f"unexpected decoder inputs: {self.dec_inputs}")
        self.h, self.w = int(self.pre["size"]["height"]), int(self.pre["size"]["width"])
        self.mean = np.asarray(self.pre["image_mean"], dtype=np.float32)
        self.std = np.asarray(self.pre["image_std"], dtype=np.float32)
        self.rescale = float(self.pre["rescale_factor"])
        self.resample = int(self.pre.get("resample", 3))
        self.start_id = int(
            self.gen.get("decoder_start_token_id", self.cfg.get("decoder_start_token_id", 2))
        )
        eos = self.gen.get("eos_token_id", self.cfg.get("eos_token_id", 2))
        self.eos_ids = {int(eos)} if not isinstance(eos, list) else {int(e) for e in eos}
        self.max_len = int(self.gen.get("max_length", 192))

    def preprocess(self, path: Path) -> np.ndarray:
        img = Image.open(path).convert("RGB").resize((self.w, self.h), Image.BICUBIC)
        arr = np.asarray(img, dtype=np.float32) * self.rescale
        arr = (arr - self.mean) / self.std
        return np.transpose(arr, (2, 0, 1))[None, ...]

    def encode(self, pixel_values: np.ndarray) -> np.ndarray:
        return self.enc.run(None, {self.enc_input: pixel_values})[0]

    def decode(self, hidden: np.ndarray, beam: int) -> list[dict]:
        vocab = self.tok.get_vocab_size()
        k = max(1, min(beam, vocab))
        beams: list[tuple[list[int], float]] = [([self.start_id], 0.0)]
        done: list[tuple[list[int], float]] = []

        for _ in range(self.max_len):
            if not beams:
                break
            ids = np.asarray([b[0] for b in beams], dtype=np.int64)
            enc = np.repeat(hidden, len(beams), axis=0)
            logits = self.dec.run(
                None, {"input_ids": ids, "encoder_hidden_states": enc}
            )[0][:, -1, :]
            logits = logits.astype(np.float64)
            logits -= logits.max(axis=1, keepdims=True)
            logp = logits - np.log(np.exp(logits).sum(axis=1, keepdims=True))

            cands: list[tuple[list[int], float]] = []
            top = np.argpartition(-logp, k - 1, axis=1)[:, :k]
            for row, toks in enumerate(top):
                for tok in toks:
                    cands.append((beams[row][0] + [int(tok)], beams[row][1] + float(logp[row, tok])))
            cands.sort(key=lambda c: normalised(c), reverse=True)
            beams = []
            for toks, score in cands:
                if toks[-1] in self.eos_ids:
                    done.append((toks, score))
                elif len(beams) < k:
                    beams.append((toks, score))
            if not beams:
                break
            # Hugging Face's early stop: once beam finished hypotheses exist, a
            # live beam that cannot reach the worst finished score is dead
            # weight. Without this the weak beams run to max_len and dominate
            # the wall clock.
            if len(done) >= k and normalised(done[0]) >= normalised(max(beams, key=normalised)):
                break

        best = done if done else beams
        best.sort(key=normalised, reverse=True)
        out = []
        for toks, score in best[: max(1, beam)]:
            text = self.tok.decode(toks, skip_special_tokens=True).strip()
            if not text:
                continue
            mean_logp = score / max(1, len(toks) - 1)
            out.append(
                {"latex": text, "score": score, "tokens": len(toks) - 1,
                 "confidence": float(math.exp(min(0.0, mean_logp)))}
            )
        return out

    def read(self, path: Path, beam: int = 4) -> list[dict]:
        t0 = time.perf_counter()
        hidden = self.encode(self.preprocess(path))
        hyps = self.decode(hidden, beam)
        elapsed = (time.perf_counter() - t0) * 1000.0
        for h in hyps:
            h["ms"] = round(elapsed, 1)
        return hyps


def normalised(beam: tuple[list[int], float]) -> float:
    tokens, score = beam
    return score / max(1, len(tokens) - 1) ** 0.6


def normalise(latex: str) -> str:
    """Collapse purely visual LaTeX so two equivalent readings compare equal."""
    s = latex.strip()
    # `\ ` (control space) is deliberately absent: it appears as the second
    # backslash of a `\\` row break and stripping it corrupts matrices.
    for junk in ("$", "\\left", "\\right", "\\!", "\\,", "\\;", "\\:", "\\quad", "\\qquad", "~"):
        s = s.replace(junk, "")
    s = re.sub(r"\\begin\{array\}\s*\{[^{}]*\}", "", s)
    s = re.sub(r"\\end\{array\}", "", s)
    for env, brackets in {
        "bmatrix": ("[", "]"),
        "pmatrix": ("(", ")"),
        "vmatrix": ("|", "|"),
        "matrix": ("", ""),
    }.items():
        s = s.replace(f"\\begin{{{env}}}", brackets[0]).replace(f"\\end{{{env}}}", brackets[1])
    for a, b in (("\\dfrac", "\\frac"), ("\\tfrac", "\\frac"), ("\\cdot", "*"), ("\\times", "*")):
        s = s.replace(a, b)
    s = "".join(s.split())
    while "{}" in s:
        s = s.replace("{}", "")
    # The model spells functions as \operatorname{sin} (letter by letter),
    # limits as \operatorname*{lim}, and upright letters as \mathrm{x}; all are
    # the same reading as \sin, \lim and x.
    s = re.sub(r"\\operatorname\*?\{([^{}]*)\}", r"\\\1", s)
    s = re.sub(r"\\mathrm\{([^{}]*)\}", r"\1", s)
    for a, b in (("^{\\prime}", "'"), ("^\\prime", "'"), ("^{'}", "'"), ("\\prime", "'"),
                 ("\\mathrm{d}", "d")):
        s = s.replace(a, b)
    # A trailing row break before the closing delimiter is visual only.
    s = s.replace("{", "").replace("}", "")
    for close in ("]", ")", "|"):
        s = s.replace("\\\\" + close, close)
    return s


def levenshtein(a: str, b: str) -> int:
    if len(a) < len(b):
        a, b = b, a
    prev = list(range(len(b) + 1))
    for i, ca in enumerate(a, 1):
        cur = [i]
        for j, cb in enumerate(b, 1):
            cur.append(min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (ca != cb)))
        prev = cur
    return prev[-1]


def load_cases(manifest: Path, samples: Path | None) -> list[dict]:
    cases = []
    if manifest and manifest.exists():
        doc = json.loads(manifest.read_text())
        for item in doc.get("images", []):
            img = manifest.parent / item["path"]
            if img.exists():
                cases.append({"image": img, "latex": item["latex"], "name": item.get("id", img.stem)})
    if samples and samples.exists():
        truth_path = Path(__file__).resolve().parent / "samples_truth.json"
        truth = json.loads(truth_path.read_text())
        for name, latex in truth.items():
            if name.startswith("_"):
                continue
            img = samples / name
            if img.exists():
                cases.append({"image": img, "latex": latex, "name": name})
    return cases


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--model-dir", type=Path, default=cache_dir())
    ap.add_argument("--manifest", type=Path, default=DEFAULT_MANIFEST)
    ap.add_argument("--samples", type=Path, default=REPO_ROOT / "scanner" / "samples",
                    help="directory of committed samples scored against samples_truth.json")
    ap.add_argument("--beam", type=int, default=4)
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--threads", type=int, default=4)
    ap.add_argument("--json", type=Path, default=None)
    args = ap.parse_args()

    if not (args.model_dir / "encoder_model.onnx").exists():
        print(f"no weights in {args.model_dir}; run scanner/tools/mfr_spike/fetch_model.py", file=sys.stderr)
        return 1

    cases = load_cases(args.manifest, args.samples)
    if args.limit:
        cases = cases[: args.limit]
    if not cases:
        print("no cases found", file=sys.stderr)
        return 1

    runner = MfrRunner(args.model_dir, args.threads)
    exact = 0
    cer_total = 0.0
    latencies = []
    rows = []
    for case in cases:
        hyps = runner.read(case["image"], args.beam)
        got = hyps[0]["latex"] if hyps else ""
        ms = hyps[0]["ms"] if hyps else 0.0
        latencies.append(ms)
        want_n, got_n = normalise(case["latex"]), normalise(got)
        ok = want_n == got_n
        exact += ok
        cer = levenshtein(want_n, got_n) / max(1, len(want_n))
        cer_total += cer
        rows.append(
            {
                "name": case["name"],
                "image": str(case["image"].relative_to(REPO_ROOT))
                if case["image"].is_relative_to(REPO_ROOT)
                else str(case["image"]),
                "want": case["latex"],
                "got": got,
                "match": ok,
                "cer": round(cer, 4),
                "ms": ms,
                "tokens": hyps[0].get("tokens", 0) if hyps else 0,
                "alternatives": [h["latex"] for h in hyps[1:]],
            }
        )
        flag = "OK  " if ok else "MISS"
        print(f"{flag} {case['name']:24s} want {case['latex']:28s} got {got}")

    n = len(rows)
    summary = {
        "model": str(args.model_dir),
        "beam": args.beam,
        "cases": n,
        "exact": exact,
        "exact_rate": round(exact / n, 4),
        "cer": round(cer_total / n, 4),
        "ms_mean": round(statistics.fmean(latencies), 1),
        "ms_median": round(statistics.median(latencies), 1),
        "baseline_exact": "12/12 on scanner/dataset (metrics.md)",
    }
    print()
    print(json.dumps(summary, indent=2))
    if args.json:
        args.json.write_text(json.dumps({"summary": summary, "rows": rows}, indent=2) + "\n")
        print(f"wrote {args.json}")
    return 0 if exact == n else 2


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Fetch the ONNX weights for the scanner-v2 accuracy spike.

Nothing here ships: the spike measures an off-the-shelf formula recogniser
against `scanner/dataset` before anyone deletes the classical pipeline. The
weights therefore live in the user cache, never in the repository.

  python3 scanner/tools/mfr_spike/fetch_model.py
  python3 scanner/tools/mfr_spike/fetch_model.py --repo breezedeus/pix2text-mfr

The Hugging Face file list is read from the model API, so a repo that changes
its ONNX layout fails loudly here instead of half-downloading.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

API = "https://huggingface.co/api/models/{repo}?blobs=true"
FILE = "https://huggingface.co/{repo}/resolve/main/{name}"

# Small files that describe the preprocessor and the vocabulary. The encoder
# and decoder are matched by suffix because some repos rename them.
WANTED_EXACT = [
    "tokenizer.json",
    "tokenizer_config.json",
    "special_tokens_map.json",
    "preprocessor_config.json",
    "config.json",
    "generation_config.json",
]
WANTED_SUFFIX = ("encoder_model.onnx", "decoder_model.onnx", "decoder_model_merged.onnx")


def cache_root() -> Path:
    base = os.environ.get("XDG_CACHE_HOME") or (Path.home() / ".cache")
    return Path(base) / "infinit" / "mfr"


def fetch(url: str, dest: Path, expect_size: int | None = None, attempts: int = 5) -> None:
    if dest.exists() and expect_size is not None and dest.stat().st_size == expect_size:
        print(f"cached  {dest.name} ({expect_size} B)")
        return
    part = dest.with_suffix(dest.suffix + ".part")
    for attempt in range(1, attempts + 1):
        try:
            with urllib.request.urlopen(url, timeout=60) as src, part.open("wb") as out:
                shutil.copyfileobj(src, out, length=1 << 20)
            size = part.stat().st_size
            if expect_size is not None and size != expect_size:
                raise RuntimeError(f"{dest.name}: got {size} bytes, expected {expect_size}")
            part.replace(dest)
            print(f"fetched {dest.name} ({size} B)")
            return
        except (urllib.error.URLError, RuntimeError, OSError) as exc:
            part.unlink(missing_ok=True)
            if attempt == attempts:
                raise
            delay = 2 ** attempt
            print(f"retry {attempt}/{attempts - 1} {dest.name}: {exc} (sleep {delay}s)",
                  file=sys.stderr)
            time.sleep(delay)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default="breezedeus/pix2text-mfr")
    args = ap.parse_args()

    with urllib.request.urlopen(API.format(repo=args.repo), timeout=60) as rsp:
        meta = json.load(rsp)
    files = {f["rfilename"]: f.get("size") for f in meta.get("siblings", [])}
    if "config.json" not in files:
        print(f"{args.repo}: config.json missing, is this a model repo?", file=sys.stderr)
        return 1

    picked = [n for n in files if n in WANTED_EXACT or n.endswith(WANTED_SUFFIX)]
    if not any(n.startswith("encoder_model") for n in picked):
        print(f"{args.repo}: no encoder_model.onnx", file=sys.stderr)
        return 1

    out_dir = cache_root() / args.repo.replace("/", "--")
    out_dir.mkdir(parents=True, exist_ok=True)
    print(f"{args.repo} -> {out_dir}")
    for name in sorted(picked):
        fetch(FILE.format(repo=args.repo, name=name), out_dir / name, files.get(name))
    print("done")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

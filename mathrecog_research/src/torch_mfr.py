"""Rebuild pix2text-mfr as a PyTorch module from the published ONNX weights.

The checkpoint is only published as ONNX, but its initializer names are the
Hugging Face names of a DeiT-small encoder + a TrOCR-small decoder, so the
weights can be transplanted into `VisionEncoderDecoderModel` unchanged.
That gives us a trainable model on the same graph the app ships.

    .venv/bin/python src/torch_mfr.py --check --limit 5

`--check` compares greedy decoding against the fp32 ONNX pair; it should be
identical token ids on every sample.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

import numpy as np
import onnx
import torch
from onnx import numpy_helper
from PIL import Image
from tokenizers import Tokenizer
from transformers import DeiTConfig, DeiTModel, TrOCRConfig, TrOCRForCausalLM
from transformers import VisionEncoderDecoderModel

sys.path.insert(0, str(Path(__file__).parent))

from inkml import list_split, read_inkml  # noqa: E402
from render import render_ink  # noqa: E402
from run_eval import DATA_DIR, preprocess  # noqa: E402

FP32_DIR = Path.home() / ".cache/infinit/mfr/breezedeus--pix2text-mfr"
INT8_DIR = Path.home() / ".cache/infinit/mfr/breezedeus--pix2text-mfr-int8"

ENC_KEYS = (
    "hidden_size", "num_hidden_layers", "num_attention_heads",
    "intermediate_size", "hidden_act", "hidden_dropout_prob",
    "attention_probs_dropout_prob", "initializer_range", "layer_norm_eps",
    "image_size", "patch_size", "num_channels", "qkv_bias",
)
DEC_KEYS = (
    "vocab_size", "d_model", "decoder_layers", "decoder_attention_heads",
    "decoder_ffn_dim", "activation_function", "max_position_embeddings",
    "dropout", "attention_dropout", "activation_dropout",
    "decoder_start_token_id", "init_std", "scale_embedding",
    "use_learned_position_embeddings", "layernorm_embedding", "pad_token_id",
    "bos_token_id", "eos_token_id", "cross_attention_hidden_size",
    "tie_word_embeddings",
)


def build_model(model_dir: Path = FP32_DIR) -> VisionEncoderDecoderModel:
    payload = json.loads((model_dir / "config.json").read_text())
    enc_cfg = DeiTConfig(**{k: payload["encoder"][k] for k in ENC_KEYS})
    dec_cfg = TrOCRConfig(**{k: payload["decoder"][k] for k in DEC_KEYS})
    encoder = DeiTModel(enc_cfg, add_pooling_layer=False)
    decoder = TrOCRForCausalLM(dec_cfg)
    model = VisionEncoderDecoderModel(config=None, encoder=encoder, decoder=decoder)
    model.config.decoder_start_token_id = dec_cfg.decoder_start_token_id
    model.config.pad_token_id = dec_cfg.pad_token_id
    model.config.eos_token_id = dec_cfg.eos_token_id
    model.eval()
    return model


def _graph(path: Path) -> tuple[dict[str, np.ndarray], onnx.GraphProto]:
    graph = onnx.load(path, load_external_data=False).graph
    tensors = {i.name: numpy_helper.to_array(i) for i in graph.initializer}
    return tensors, graph


def _encoder_key(path: str) -> str | None:
    """`encoder/layer.0/attention/attention/query/MatMul` -> state-dict key."""
    parts = [p for p in path.split("/") if p]
    if len(parts) < 3 or parts[0] != "encoder":
        return None
    if parts[1] == "embeddings":
        return "encoder." + ".".join(parts[1:-1])
    if not parts[1].startswith("layer."):
        return None
    layer = "encoder.layers." + parts[1].split(".", 1)[1]
    tail = parts[2:-1]
    if tail[:2] == ["attention", "attention"] and len(tail) == 3:
        head = {"query": "q_proj", "key": "k_proj", "value": "v_proj"}[tail[2]]
        return f"{layer}.attention.{head}"
    if tail == ["attention", "output", "dense"]:
        return f"{layer}.attention.o_proj"
    if tail == ["intermediate", "dense"]:
        return f"{layer}.mlp.fc1"
    if tail == ["output", "dense"]:
        return f"{layer}.mlp.fc2"
    return f"{layer}." + ".".join(tail)


def _decoder_key(path: str) -> str | None:
    """`decoder/decoder/layers.0/fc1/MatMul` -> state-dict key."""
    parts = [p for p in path.split("/") if p]
    if len(parts) < 3 or parts[0] != "decoder":
        return None
    if parts[1] == "output_projection":
        return "decoder.output_projection"
    if parts[1] == "decoder":
        return "decoder.model.decoder." + ".".join(parts[2:-1])
    return None


def _linear_tensors(tensors: dict[str, np.ndarray], graph: onnx.GraphProto,
                    rename) -> dict[str, torch.Tensor]:
    """Attach the constant-folded MatMul operands to their module paths."""
    out: dict[str, torch.Tensor] = {}
    for node in graph.node:
        if node.op_type != "MatMul":
            continue
        key = rename(node.name)
        if key is None:
            continue
        consts = [i for i in node.input if i in tensors and tensors[i].ndim == 2]
        if len(consts) != 1:
            continue
        weight = tensors[consts[0]]
        # The export stores Linear weights in [in, out]; torch wants [out, in].
        out[key + ".weight"] = torch.from_numpy(np.ascontiguousarray(weight.T.copy()))
    return out


def _encoder_named_key(name: str) -> str | None:
    """Translate an initializer name (`embeddings.cls_token`) to the state dict."""
    if name.startswith("embeddings."):
        return "encoder." + name
    match = re.match(r"encoder\.layer\.(\d+)\.(.*)$", name)
    if not match:
        return "encoder." + name if name.startswith("layernorm.") else None
    layer, tail = match.group(1), match.group(2)
    for old, new in (
        ("attention.attention.query.", "attention.q_proj."),
        ("attention.attention.key.", "attention.k_proj."),
        ("attention.attention.value.", "attention.v_proj."),
        ("attention.output.dense.", "attention.o_proj."),
        ("intermediate.dense.", "mlp.fc1."),
        ("output.dense.", "mlp.fc2."),
    ):
        if tail.startswith(old):
            tail = new + tail[len(old):]
            break
    return f"encoder.layers.{layer}.{tail}"


def load_onnx_weights(model: VisionEncoderDecoderModel, model_dir: Path = FP32_DIR) -> tuple[list[str], list[str]]:
    enc_tensors, enc_graph = _graph(model_dir / "encoder_model.onnx")
    dec_tensors, dec_graph = _graph(model_dir / "decoder_model.onnx")

    state = model.state_dict()
    fresh: dict[str, torch.Tensor] = {}
    for key, value in _linear_tensors(enc_tensors, enc_graph, _encoder_key).items():
        fresh[key] = value
    for key, value in _linear_tensors(dec_tensors, dec_graph, _decoder_key).items():
        fresh[key] = value

    # Everything else is a named initializer (biases, norms, embeddings).
    for name, value in enc_tensors.items():
        if name.startswith("onnx::"):
            continue
        key = _encoder_named_key(name)
        if key and key in state and state[key].shape == torch.Size(value.shape):
            fresh[key] = torch.from_numpy(value.copy())
    for name, value in dec_tensors.items():
        if name.startswith("onnx::"):
            continue
        if name in state and state[name].shape == torch.Size(value.shape):
            fresh[name] = torch.from_numpy(value.copy())

    missing, unexpected = model.load_state_dict(fresh, strict=False)
    return [k for k in missing if not k.endswith("position_ids")], unexpected


def tokenizer(model_dir: Path = INT8_DIR) -> Tokenizer:
    return Tokenizer.from_file(str(model_dir / "tokenizer.json"))


def pixels_for(image: Image.Image) -> torch.Tensor:
    return torch.from_numpy(preprocess(image))


def greedy_torch(model: VisionEncoderDecoderModel, tok: Tokenizer, image: Image.Image,
                 max_new_tokens: int = 96) -> list[int]:
    ids = [2]
    with torch.inference_mode():
        hidden = model.encoder(pixel_values=pixels_for(image)).last_hidden_state
        for _ in range(max_new_tokens):
            out = model.decoder(input_ids=torch.tensor([ids]), encoder_hidden_states=hidden)
            nxt = int(out.logits[0, -1].argmax())
            if nxt == 2:
                break
            ids.append(nxt)
    return ids[1:]


def greedy_onnx(model_dir: Path, image: Image.Image, max_new_tokens: int = 96) -> list[int]:
    import onnxruntime as ort

    sess = ort.InferenceSession(str(model_dir / "encoder_model.onnx"), providers=["CPUExecutionProvider"])
    dec = ort.InferenceSession(str(model_dir / "decoder_model.onnx"), providers=["CPUExecutionProvider"])
    hidden = sess.run(None, {"pixel_values": pixels_for(image).numpy()})[0]
    ids = [2]
    for _ in range(max_new_tokens):
        logits = dec.run(None, {"input_ids": np.array([ids], dtype=np.int64),
                                "encoder_hidden_states": hidden})[0]
        nxt = int(logits[0, -1].argmax())
        if nxt == 2:
            break
        ids.append(nxt)
    return ids[1:]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="compare with the ONNX graph")
    ap.add_argument("--limit", type=int, default=5)
    ap.add_argument("--split", default="test")
    args = ap.parse_args()

    model = build_model()
    missing, unexpected = load_onnx_weights(model)
    print(f"params: {sum(p.numel() for p in model.parameters())/1e6:.1f}M")
    print(f"missing: {missing}")
    print(f"unexpected: {unexpected}")
    if not args.check:
        return 0

    tok = tokenizer()
    files = list_split(DATA_DIR, args.split)[: args.limit]
    same = 0
    for path in files:
        image = render_ink(read_inkml(path))
        a = greedy_torch(model, tok, image)
        b = greedy_onnx(FP32_DIR, image)
        match = a == b
        same += match
        print(("OK   " if match else "DIFF ") + path.stem)
        if not match:
            print("  torch:", tok.decode(a))
            print("  onnx :", tok.decode(b))
    print(f"{same}/{len(files)} identical token sequences")
    return 0 if same == len(files) else 1


if __name__ == "__main__":
    raise SystemExit(main())

# Environment (measured)

Captured at the start of the recognition spike, 2026-11-28.

| Item | Value | How measured |
|---|---|---|
| OS | Fedora Linux 45 (KDE Plasma Desktop Edition) | `/etc/os-release` |
| CPU | 13th Gen Intel Core i7-13620H, 16 threads | `lscpu` |
| RAM | 7.3 GiB total, ~2.3 GiB available, 7.3 GiB swap | `free -h` |
| Disk | 180 GiB free on `/home` | `df -h` |
| GPU | none (CPU-only inference) | no CUDA device |
| Network | huggingface.co 200, github.com 200, pypi.org 200 | `curl -o /dev/null -w '%{http_code}'` |
| Download rate | ~1.3 MB/s from `storage.googleapis.com` (20 MiB in 16.4 s) | ranged `curl` |
| Python (system) | 3.15.2, no `torch`, no `onnxruntime` wheels used | `python3 --version` |
| Python (venv) | 3.12.16 via `uv`, isolated under `mathrecog_research/.venv` | `uv venv --python 3.12` |
| onnxruntime | 1.32.0 (CPUExecutionProvider) | import check |
| numpy / pillow / tokenizers | 2.5.5 / 13.0.0 / 0.23.3 | import check |
| Host repo | `/home/RooTx/Desktop/infinit`, branch `main`, clean, HEAD `0887109` | `git status`, `git log` |

Notes:

- The system Python 3.15 has no wheels for `torch`/`onnxruntime`, so every
  Python experiment runs in the `uv`-managed 3.12 venv. Nothing was installed
  into the system interpreter.
- The 3.1 GB MathWriting archive would take ~40 minutes at the measured rate,
  so the spike uses the 1.5 MB excerpt archive, which contains 100 inks for
  each of `train`, `valid`, `test`, `synthetic` and `symbols`.
- 2.3 GiB of available RAM is enough for the 110 MB pix2text-mfr ONNX pair;
  it is not enough for a comfortable PyTorch + PaddlePaddle stack at the same
  time, which is why the candidates are measured one at a time.

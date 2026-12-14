#!/usr/bin/env bash
# Rebuild and measure the committed scanner corpus.
#
# The typed half is checked against the exact solver, the rendered half is fed
# to the shipped INT8 recognizer and then to the solver.  Needs the ONNX
# Runtime shared library and a core built with INFINIT_WITH_ONNX.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

python3 scanner/tools/build_corpus.py
export LD_LIBRARY_PATH="$ROOT/scanner/third_party/onnxruntime/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
python3 scanner/tools/run_corpus.py "$@"

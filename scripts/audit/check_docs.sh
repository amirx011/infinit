#!/usr/bin/env bash
# Execute every runnable example in README.md and docs/**/*.md (phase 5).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"
python3 python/audit/check_docs.py
python3 python/audit/check_input_guide.py
echo "check_docs: OK"

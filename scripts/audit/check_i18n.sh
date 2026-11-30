#!/usr/bin/env bash
# Key parity, placeholders, empty values and the frozen English-prose budget.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"
python3 -m pytest -q python/tests/test_i18n_guard.py
echo "check_i18n: OK"

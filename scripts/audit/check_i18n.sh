#!/usr/bin/env bash
# Manifest/codegen freshness, key parity, placeholders, empty values and the
# frozen English-prose budget.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"
python3 scripts/i18n/gen_keys.py --check
python3 scripts/i18n/report.py --check --quiet
python3 -m pytest -q python/tests/test_i18n_guard.py python/tests/test_i18n_tools.py
echo "check_i18n: OK"

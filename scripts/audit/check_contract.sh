#!/usr/bin/env bash
# Validate every fixed corpus response against the JSON contract (phase 5).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"
python3 python/audit/contract.py
echo "check_contract: OK"

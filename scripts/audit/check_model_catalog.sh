#!/usr/bin/env bash
# Curated catalogue schema, pinned revisions/SHA-256 and Dart mirror lock-step.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"
python3 scripts/audit/verify_model_catalog.py
echo "check_model_catalog: OK"

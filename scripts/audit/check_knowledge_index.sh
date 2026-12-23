#!/usr/bin/env bash
# Validate the bundled offline assistant knowledge index and manifest.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
python3 "$ROOT/scripts/audit/check_knowledge_index.py"

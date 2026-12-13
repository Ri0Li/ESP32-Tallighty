#!/usr/bin/env bash
# Local: stage gitignored bins into .deploy/, then wrangler deploy (not used by Workers Builds).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

bash scripts/stage-deploy.sh
npm exec -- wrangler deploy "$@"
echo "Published to tallighty.rioli.app (bins from your local build)."
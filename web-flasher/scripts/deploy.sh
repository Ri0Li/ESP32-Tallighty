#!/usr/bin/env bash
# Stage locally built bins (gitignored) into .deploy/, then wrangler deploy.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

if [[ ! -f bins/bootloader.bin || ! -f bins/firmware.bin || ! -f bins/littlefs.bin || ! -f bins/partitions.bin || ! -f bins/boot_app0.bin ]]; then
  echo "Missing web-flasher/bins/*.bin — build firmware first, then run:" >&2
  echo "  cd firmware && python3 scripts/prepare_web_flasher.py" >&2
  exit 1
fi

rm -rf .deploy
mkdir -p .deploy/bins
cp index.html manifest.json .deploy/
cp bins/*.bin .deploy/bins/

npm exec -- wrangler deploy "$@"
echo "Published to tallighty.rioli.app (bins from your local build)."

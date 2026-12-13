#!/usr/bin/env bash
# Copy index.html, manifest.json, and bins/*.bin into .deploy/ for wrangler static assets.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

required_bins=(bootloader.bin firmware.bin littlefs.bin partitions.bin boot_app0.bin)
missing=()
for f in "${required_bins[@]}"; do
  [[ -f "bins/$f" ]] || missing+=("$f")
done

if ((${#missing[@]} > 0)); then
  echo "Missing web-flasher/bins: ${missing[*]}" >&2
  echo "Build firmware and copy artifacts, then re-run staging:" >&2
  echo "  cd firmware && pio run -c platformio.c3-mini.ini -e c3-mini \\" >&2
  echo "    && pio run -c platformio.c3-mini.ini -e c3-mini -t buildfs \\" >&2
  echo "    && python3 scripts/prepare_web_flasher.py" >&2
  exit 1
fi

rm -rf .deploy
mkdir -p .deploy/bins
cp index.html manifest.json .deploy/
cp bins/*.bin .deploy/bins/
echo "Staged static assets in web-flasher/.deploy/"
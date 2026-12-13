#!/usr/bin/env bash
# Workers Builds (Cloudflare dashboard Git): compile SuperMini firmware and stage .deploy/.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
REPO_ROOT="$(cd "$ROOT/.." && pwd)"
FIRMWARE="$REPO_ROOT/firmware"

cd "$ROOT"

if [[ "${SKIP_FIRMWARE_BUILD:-}" == "1" ]]; then
  echo "SKIP_FIRMWARE_BUILD=1 — using existing web-flasher/bins/*.bin"
else
  if [[ ! -d "$FIRMWARE" ]]; then
    echo "Firmware directory not found at $FIRMWARE (is the Worker root set to web-flasher under the full repo clone?)" >&2
    exit 1
  fi

  echo "Installing PlatformIO (pip)…"
  python3 -m pip install --quiet platformio

  cd "$FIRMWARE"
  echo "Building SuperMini firmware…"
  pio run -c platformio.c3-mini.ini -e c3-mini
  echo "Building SuperMini LittleFS…"
  pio run -c platformio.c3-mini.ini -e c3-mini -t buildfs
  python3 scripts/prepare_web_flasher.py
  cd "$ROOT"
fi

bash "$ROOT/scripts/stage-deploy.sh"
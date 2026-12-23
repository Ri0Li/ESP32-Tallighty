#!/usr/bin/env bash
# Copy a tallighty-config JSON into LittleFS as /import-config.json, flash,
# then remove the local staging copy so secrets are not left in git.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
SKU="L"
DATA_DIR=""
IMPORT_NAME="import-config.json"
IMPORT_PATH=""

usage() {
  cat <<'EOF'
Usage: flash-with-config.sh [options] <tallighty-config.json>

Options:
  --sku SKU         Board firmware: L (default) or S
  -e, --env ENV     PlatformIO env: c3-mini (default) or xiao
  --fs-only         Only upload LittleFS (config import file); skip app upload
  --app-only        Only upload firmware; still stages config for a later uploadfs
  -h, --help        Show this help

On boot, firmware stages /import-config.json the same way first-setup Restore backup does.
The portal then asks for the login password and the rest of setup. Confirm applies the file and deletes it.
Serial: "[boot] staged /import-config.json for setup" on success.
EOF
}

ENV="c3-mini"
UPLOAD_APP=1
UPLOAD_FS=1
CONFIG=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --sku)
      SKU="${2:?}"
      shift 2
      ;;
    -e|--env)
      ENV="${2:?}"
      shift 2
      ;;
    --fs-only)
      UPLOAD_APP=0
      shift
      ;;
    --app-only)
      UPLOAD_FS=0
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    -*)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
    *)
      if [[ -n "$CONFIG" ]]; then
        echo "Unexpected argument: $1" >&2
        usage >&2
        exit 1
      fi
      CONFIG="$1"
      shift
      ;;
  esac
done

case "$SKU" in
  L|l) SKU="L" ;;
  S|s) SKU="S" ;;
  *)
    echo "Unknown SKU: $SKU (use L or S)" >&2
    exit 1
    ;;
esac

DATA_DIR="$REPO_ROOT/firmware/$SKU/data"
IMPORT_PATH="$DATA_DIR/$IMPORT_NAME"
FIRMWARE_DIR="$REPO_ROOT/firmware/$SKU"

if [[ -z "$CONFIG" ]]; then
  usage >&2
  exit 1
fi

if [[ ! -d "$FIRMWARE_DIR" ]]; then
  echo "Firmware project not found: $FIRMWARE_DIR" >&2
  exit 1
fi

if [[ ! -f "$CONFIG" ]]; then
  echo "Config file not found: $CONFIG" >&2
  exit 1
fi

case "$ENV" in
  c3-mini)
    PIO=(pio run -e c3-mini)
    ;;
  xiao)
    PIO=(pio run -e esp32-c3-devkitm-1)
    ;;
  *)
    echo "Unknown env: $ENV (use c3-mini or xiao)" >&2
    exit 1
    ;;
esac

cleanup() {
  rm -f "$IMPORT_PATH"
}
trap cleanup EXIT

mkdir -p "$DATA_DIR"
cp "$CONFIG" "$IMPORT_PATH"
echo "Staged $IMPORT_PATH (removed on exit)"

cd "$FIRMWARE_DIR"

if [[ "$UPLOAD_APP" -eq 1 ]]; then
  "${PIO[@]}" -t upload
fi
if [[ "$UPLOAD_FS" -eq 1 ]]; then
  "${PIO[@]}" -t uploadfs
fi

echo "Done. Device will stage the config on next boot. Open the hotspot and finish setup."
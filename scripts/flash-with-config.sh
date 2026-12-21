#!/usr/bin/env bash
# Copy an exported tallighty-config JSON into LittleFS as /import-config.json, flash,
# then remove the local staging copy so secrets are not left in git.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
DATA_DIR="$REPO_ROOT/firmware/data"
IMPORT_NAME="import-config.json"
IMPORT_PATH="$DATA_DIR/$IMPORT_NAME"

usage() {
  cat <<'EOF'
Usage: flash-with-config.sh [options] <tallighty-config.json>

Options:
  -e, --env ENV     PlatformIO env: c3-mini (default) or xiao
  --fs-only         Only upload LittleFS (config import file); skip app upload
  --app-only        Only upload firmware; still stages config for a later uploadfs
  -h, --help        Show this help

On boot, firmware applies /import-config.json once (same rules as first-setup Restore backup), then deletes it.
Serial: "[boot] applied /import-config.json (one-shot)" on success.
EOF
}

ENV="c3-mini"
UPLOAD_APP=1
UPLOAD_FS=1
CONFIG=""

while [[ $# -gt 0 ]]; do
  case "$1" in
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

if [[ -z "$CONFIG" ]]; then
  usage >&2
  exit 1
fi

if [[ ! -f "$CONFIG" ]]; then
  echo "Config file not found: $CONFIG" >&2
  exit 1
fi

case "$ENV" in
  c3-mini)
    PIO=(pio run -c platformio.c3-mini.ini -e c3-mini)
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

cd "$REPO_ROOT/firmware"

if [[ "$UPLOAD_APP" -eq 1 ]]; then
  "${PIO[@]}" -t upload
fi
if [[ "$UPLOAD_FS" -eq 1 ]]; then
  "${PIO[@]}" -t uploadfs
fi

echo "Done. Device will import config on next boot (one-shot)."
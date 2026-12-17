#!/usr/bin/env bash
# Export tallighty-config JSON over the ESP32-C3 USB serial port.
set -euo pipefail

SERIAL_TIMEOUT=12

usage() {
  cat <<EOF
Usage: export-device-config.sh [options]

Read the device configuration over USB serial and write tallighty-config
JSON. That is the same file as portal Config → Export, and web-config
import accepts it.

Plug in the ESP32-C3 with a USB cable. The script opens the USB serial
port at 115200, sends the line "export", and saves the JSON line the
firmware prints. It does not join the setup hotspot.

Options:
  -p, --port PORT    USB serial device (default: the only /dev/cu.usbmodem* port)
  -o, --output FILE  Output path (default: tallighty-config-<suffix>.json, else tallighty-config.json)
  -H, --host HOST    Optional. Download GET http://HOST/config/export instead of USB.
                     Not used unless you pass this flag.
  -h, --help         Show this help

The file includes the Wi-Fi password. It records the hotspot name, but a
light ignores that name on import. The hotspot has no password. On success
the script prints the output path and replaces that file if it already exists.

Examples:
  ./scripts/export-device-config.sh
  ./scripts/export-device-config.sh --port /dev/cu.usbmodem1101
  ./scripts/export-device-config.sh -o ./tallighty-config.json
EOF
}

HOST=""
PORT=""
OUT=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    -H|--host)
      if [[ $# -lt 2 || -z "$2" || "$2" == -* ]]; then
        echo "Missing value for $1" >&2
        exit 1
      fi
      HOST="$2"
      shift 2
      ;;
    -p|--port)
      if [[ $# -lt 2 || -z "$2" || "$2" == -* ]]; then
        echo "Missing value for $1" >&2
        exit 1
      fi
      PORT="$2"
      shift 2
      ;;
    -o|--output)
      if [[ $# -lt 2 || -z "$2" || "$2" == -* ]]; then
        echo "Missing value for $1" >&2
        exit 1
      fi
      OUT="$2"
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    --)
      shift
      break
      ;;
    -*)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
    *)
      echo "Unexpected argument: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

if [[ $# -gt 0 ]]; then
  echo "Unexpected argument: $1" >&2
  usage >&2
  exit 1
fi

if [[ -n "$HOST" && -n "$PORT" ]]; then
  echo "Use USB (--port) or HTTP (--host), not both." >&2
  exit 1
fi

if [[ -n "$OUT" && "$OUT" == */ && ${#OUT} -gt 1 ]]; then
  echo "Output path is a directory: $OUT" >&2
  exit 1
fi

if ! command -v python3 >/dev/null 2>&1; then
  echo "python3 is required." >&2
  exit 1
fi

detect_usb_port() {
  local nullglob_state p
  local matches=()
  nullglob_state="$(shopt -p nullglob)"
  shopt -s nullglob
  for p in /dev/cu.usbmodem*; do
    matches+=("$p")
  done
  eval "$nullglob_state"
  if [[ ${#matches[@]} -eq 0 ]]; then
    echo "No USB serial port found (/dev/cu.usbmodem*). Plug in the ESP32-C3 or pass --port." >&2
    return 1
  fi
  if [[ ${#matches[@]} -gt 1 ]]; then
    echo "More than one USB serial port. Pass --port." >&2
    printf '  %s\n' "${matches[@]}" >&2
    return 1
  fi
  printf '%s\n' "${matches[0]}"
}

TMP="$(mktemp "${TMPDIR:-/tmp}/tallighty-config.XXXXXX")"
cleanup() {
  if [[ -n "${TMP:-}" ]]; then
    rm -f "$TMP"
  fi
}
trap cleanup EXIT

download_http() {
  if ! command -v curl >/dev/null 2>&1; then
    echo "curl is required for --host." >&2
    exit 1
  fi
  local host="$HOST"
  host="${host#http://}"
  host="${host#https://}"
  host="${host%%/*}"
  if [[ -z "$host" || ! "$host" =~ ^[A-Za-z0-9._:-]+$ ]]; then
    echo "Invalid device host." >&2
    exit 1
  fi
  local url="http://${host}/config/export"
  local curl_err=0
  local http_code
  http_code="$(curl -sS --connect-timeout 5 --max-time 15 \
    -o "$TMP" -w '%{http_code}' -- "$url")" || curl_err=$?
  if [[ "$curl_err" -ne 0 || -z "$http_code" || "$http_code" == "000" ]]; then
    echo "Cannot reach the device at ${url}." >&2
    echo "USB is the default. Plug in the ESP32-C3 and run ./scripts/export-device-config.sh" >&2
    exit 1
  fi
  if [[ "$http_code" != "200" ]]; then
    echo "Device at ${url} returned HTTP ${http_code}." >&2
    if [[ -s "$TMP" ]]; then
      head -c 200 "$TMP" | tr '\n' ' ' >&2
      echo >&2
    fi
    exit 1
  fi
}

download_usb() {
  python3 - "$PORT" "$TMP" "$SERIAL_TIMEOUT" <<'PY'
import array
import errno
import json
import os
import select
import sys
import termios
import time

port = sys.argv[1]
out_path = sys.argv[2]
timeout_s = float(sys.argv[3])


def fail(message):
    sys.stderr.write(message.rstrip() + "\n")
    sys.exit(1)


def drop_modem_lines(fd):
    """Leave DTR and RTS low so opening the port does not reset the chip."""
    import fcntl

    bits = 0
    if hasattr(termios, "TIOCM_DTR"):
        bits |= termios.TIOCM_DTR
    if hasattr(termios, "TIOCM_RTS"):
        bits |= termios.TIOCM_RTS
    if bits == 0 or not hasattr(termios, "TIOCMBIC"):
        return
    try:
        fcntl.ioctl(fd, termios.TIOCMBIC, bits)
    except (OSError, TypeError):
        buf = array.array("i", [bits])
        try:
            fcntl.ioctl(fd, termios.TIOCMBIC, buf, True)
        except OSError:
            pass


def open_port(path):
    import fcntl

    try:
        fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    except OSError as exc:
        fail(f"Cannot open {path}: {exc.strerror or exc}")
    try:
        if hasattr(termios, "TIOCEXCL"):
            try:
                fcntl.ioctl(fd, termios.TIOCEXCL)
            except OSError as exc:
                if exc.errno == errno.EBUSY:
                    os.close(fd)
                    fail(f"Cannot open {path}: device is busy")
        attrs = termios.tcgetattr(fd)
        attrs[0] = 0
        attrs[1] = 0
        cflag = attrs[2]
        cflag &= ~(termios.PARENB | termios.CSTOPB | termios.CSIZE)
        cflag |= termios.CS8 | termios.CLOCAL | termios.CREAD
        attrs[2] = cflag
        attrs[3] = 0
        attrs[4] = termios.B115200
        attrs[5] = termios.B115200
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 0
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        drop_modem_lines(fd)
        termios.tcflush(fd, termios.TCIFLUSH)
    except OSError as exc:
        os.close(fd)
        fail(f"Cannot configure {path}: {exc.strerror or exc}")
    return fd


def write_all(fd, data, deadline):
    view = memoryview(data)
    while len(view):
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            return False
        _, writable, _ = select.select([], [fd], [], min(0.5, remaining))
        if not writable:
            continue
        try:
            count = os.write(fd, view)
        except BlockingIOError:
            continue
        except InterruptedError:
            continue
        if count <= 0:
            return False
        view = view[count:]
    return True


def config_from_line(line):
    line = line.strip()
    if not line.startswith("{"):
        return None, None
    try:
        doc = json.loads(line)
    except json.JSONDecodeError:
        return None, None
    if not isinstance(doc, dict) or doc.get("format") != "tallighty-config":
        return None, None
    version = doc.get("version", 1)
    if isinstance(version, bool) or not isinstance(version, int) or version < 1 or version > 1:
        return None, "bad-version"
    return line, None


fd = open_port(port)
try:
    deadline = time.monotonic() + timeout_s
    next_send = time.monotonic()
    pending = bytearray()
    saved = None
    port_closed = False
    while time.monotonic() < deadline and saved is None:
        now = time.monotonic()
        if now >= next_send:
            if not write_all(fd, b"export\n", deadline):
                fail(f"Cannot write to {port}.")
            next_send = time.monotonic() + 1.0
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        readable, _, _ = select.select([fd], [], [], min(0.2, remaining))
        if not readable:
            continue
        try:
            chunk = os.read(fd, 4096)
        except BlockingIOError:
            continue
        except InterruptedError:
            continue
        if chunk == b"":
            port_closed = True
            break
        pending.extend(chunk)
        if len(pending) > 1024 * 1024:
            del pending[:-4096]
        while b"\n" in pending and saved is None:
            raw, _, rest = pending.partition(b"\n")
            pending = bytearray(rest)
            if len(raw) > 65536:
                continue
            try:
                text = raw.decode("utf-8")
            except UnicodeDecodeError:
                continue
            line, problem = config_from_line(text)
            if problem == "bad-version":
                fail("Unsupported config version.")
            if line is not None:
                saved = line
    if saved is None:
        if port_closed:
            fail(f"Serial port {port} closed before the device answered.")
        fail(
            f'No config reply on {port}. The device did not answer the USB command "export".'
        )
    with open(out_path, "w", encoding="utf-8") as handle:
        handle.write(saved)
        handle.write("\n")
finally:
    os.close(fd)
PY
}

if [[ -n "$HOST" ]]; then
  download_http
else
  if [[ -z "$PORT" ]]; then
    PORT="$(detect_usb_port)" || exit 1
  fi
  if [[ ! -e "$PORT" ]]; then
    echo "Serial port not found: $PORT" >&2
    exit 1
  fi
  download_usb
fi

python3 - "$TMP" <<'PY'
import json
import sys

path = sys.argv[1]
try:
    with open(path, encoding="utf-8") as handle:
        doc = json.load(handle)
except json.JSONDecodeError:
    sys.stderr.write("Device response is not tallighty-config JSON.\n")
    sys.exit(2)

if not isinstance(doc, dict) or doc.get("format") != "tallighty-config":
    sys.stderr.write('Expected format "tallighty-config".\n')
    sys.exit(2)

version = doc.get("version", 1)
if isinstance(version, bool) or not isinstance(version, int) or version < 1 or version > 1:
    sys.stderr.write("Unsupported config version.\n")
    sys.exit(2)
PY

if [[ -z "$OUT" ]]; then
  name="$(python3 - "$TMP" <<'PY'
import json
import re
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    doc = json.load(handle)
suffix = doc.get("apSuffix")
if isinstance(suffix, str) and re.fullmatch(r"[A-Za-z0-9._-]+", suffix):
    print(f"tallighty-config-{suffix}.json")
else:
    print("tallighty-config.json")
PY
)"
  name="$(basename -- "$name")"
  if [[ -z "$name" || ! "$name" =~ ^tallighty-config(-[A-Za-z0-9._-]+)?\.json$ || "$name" == "." || "$name" == ".." ]]; then
    name="tallighty-config.json"
  fi
  OUT="$name"
fi

if [[ -d "$OUT" ]]; then
  echo "Output path is a directory: $OUT" >&2
  exit 1
fi

dest_dir="$(dirname -- "$OUT")"
if [[ ! -d "$dest_dir" ]]; then
  echo "Output directory does not exist: $dest_dir" >&2
  exit 1
fi

abs_dir="$(cd -- "$dest_dir" && pwd)"
abs_out="${abs_dir}/$(basename -- "$OUT")"
mv -f -- "$TMP" "$abs_out"
TMP=""
echo "Wrote ${abs_out}"

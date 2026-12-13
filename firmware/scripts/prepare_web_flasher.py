#!/usr/bin/env python3
"""Copy PlatformIO build artifacts into web-flasher/bins for ESP Web Tools."""

from __future__ import annotations

import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / "firmware"
FLASHER_BINS = ROOT / "web-flasher" / "bins"
ENV = "c3-mini"
BUILD = FIRMWARE / ".pio" / "build" / ENV

# Prefer the C3 SuperMini build; fall back to XIAO env if needed.
ALT_BUILD = FIRMWARE / ".pio" / "build" / "esp32-c3-devkitm-1"


def find_boot_app0() -> Path:
    home = Path.home() / ".platformio" / "packages"
    matches = sorted(home.glob("framework-arduinoespressif32*/tools/partitions/boot_app0.bin"))
    if not matches:
        raise FileNotFoundError(
            "boot_app0.bin not found under ~/.platformio/packages/framework-arduinoespressif32*"
        )
    return matches[-1]


def main() -> int:
    build = BUILD if BUILD.is_dir() else ALT_BUILD
    if not build.is_dir():
        print(f"Build dir missing: {BUILD} (or {ALT_BUILD})", file=sys.stderr)
        print("Run: pio run -c platformio.c3-mini.ini -e c3-mini && pio run -c platformio.c3-mini.ini -e c3-mini -t buildfs", file=sys.stderr)
        return 1

    required = {
        "bootloader.bin": build / "bootloader.bin",
        "partitions.bin": build / "partitions.bin",
        "firmware.bin": build / "firmware.bin",
        "littlefs.bin": build / "littlefs.bin",
        "boot_app0.bin": find_boot_app0(),
    }
    missing = [name for name, path in required.items() if not path.is_file()]
    if missing:
        print("Missing artifacts: " + ", ".join(missing), file=sys.stderr)
        if "littlefs.bin" in missing:
            print("Build FS with: pio run -c platformio.c3-mini.ini -e c3-mini -t buildfs", file=sys.stderr)
        return 1

    FLASHER_BINS.mkdir(parents=True, exist_ok=True)
    for name, src in required.items():
        dest = FLASHER_BINS / name
        shutil.copy2(src, dest)
        print(f"copied {src} -> {dest} ({dest.stat().st_size} bytes)")
    print("web-flasher bins ready")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

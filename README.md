![Logo](assets/images/banner.svg)

# ESP32 Tallighty

ESP32 Tallighty is a wireless tally light for live production. It connects to [Tally Arbiter](https://github.com/josephdadams/TallyArbiter) and shows program/preview status and the camera number on two back-to-back 8×8 LED displays.

Two board versions live in this repo. **L** is the original board. **S** is the smaller board. Each version has its own firmware and captive portal files.

- Socket.IO link to Tally Arbiter
- Three buttons, no menu
- Captive portal for Wi‑Fi and server settings
- Export / upload JSON over USB to clone settings; the [config site](web-config/) follows the same stepwise first setup and control page
- USB flash for firmware and the setup UI (LittleFS)
- Operator and talent faces, with the camera number on by default

## Hardware

Folder layout: [`hardware/README.md`](hardware/README.md).

### Tallighty L

ESP32-C3 SuperMini (through-hole module). The firmware also targets the Seeed XIAO ESP32-C3. Two 8×8 WS2812B matrices, wired through JST-XH on the PCB. Gerbers are in [`hardware/L/pcb`](hardware/L/pcb); KiCad sources are in [`hardware/L/kicad`](hardware/L/kicad). Surface-mount and through-hole soldering.

| Reference | Value | Qty | Footprint |
|-----------|-------|-----|-----------|
| C1,C2 | 100n | 2 | Capacitor_SMD:C_1206_3216Metric |
| D1,D2 | WS2812B | 2 | Connector_JST:JST_XH_B3B-XH-A_1x03_P2.50mm_Vertical |
| H1,H2,H3,H4 | MountingHole_Pad | 4 | MountingHole:MountingHole_2.2mm_M2_Pad_Via |
| R1,R2,R3,R4,R5,R6 | 100 | 6 | Resistor_SMD:R_1206_3216Metric |
| SW1,SW2,SW3 | SW_Push | 3 | Button_Switch_THT:SW_Tactile_SKHH_Angled |
| U1 | ESP32-C3_SUPERMINI_TH | 1 | ESP32-C3_SUPERMINI_TH:MODULE_ESP32-C3_SUPERMINI_TH |

| Function | GPIO |
|----------|------|
| Button UP | 0 |
| Button SET | 1 |
| Button DOWN | 3 |
| Camera matrix data | 21 |
| Talent matrix data | 20 |

### Tallighty S

KiCad sources belong in [`hardware/S/kicad`](hardware/S/kicad). Gerbers belong in [`hardware/S/pcb`](hardware/S/pcb). Firmware starts in [`firmware/S`](firmware/S), copied from L. Fill in the S BOM and pin map here once the board is drawn.

## Build and flash

Install [PlatformIO](https://platformio.org/) and work from the matching firmware folder: [`firmware/L`](firmware/L) or [`firmware/S`](firmware/S). SuperMini is the default env. XIAO: `-e esp32-c3-devkitm-1`. Bins: `.pio/build/c3-mini/` (XIAO: `.pio/build/esp32-c3-devkitm-1/`). Each project has its own [`partitions_ota.csv`](firmware/L/partitions_ota.csv): two 1.5 MB app slots, ~896 KB LittleFS.

```bash
cd firmware/L                 # or firmware/S
pio run -e c3-mini            # firmware.bin
pio run -e c3-mini -t buildfs # littlefs.bin
pio run -e c3-mini -t upload
pio run -e c3-mini -t uploadfs
```

`uploadfs` once, and after that version’s `data` folder changes (`index.html`, `portal-theme.css`, `portal.js`). `upload` leaves NVS. Local portal preview: `python3 scripts/portal-dev.py` for L, or `python3 scripts/portal-dev.py --sku S`, then `http://127.0.0.1:8765/`.

Erase NVS only (PlatformIO's Python, not `pio pkg exec esptool.py`): `~/.platformio/penv/bin/python -m esptool --chip esp32c3 erase-region 0x9000 0x5000`

Whole flash, then `upload` and `uploadfs`: `cd firmware/L && pio run -e c3-mini -t erase` (S: `cd firmware/S`). XIAO: `cd firmware/L && pio run -e esp32-c3-devkitm-1 -t erase`. A wipe clears the portal password. The hotspot name returns to `Tally-` plus the last 3 digits of the MAC. **UP** + **DOWN** together does the same without USB: the faces flash white, then the unit restarts. There is no countdown.

## Setup

The hotspot is an open network named `Tally-` plus the last 3 digits of the MAC, for example `Tally-042`. Join it and open `http://192.168.4.1`. The first visit sets this unit’s portal password, Wi‑Fi, and the Tally Arbiter address. Later visits ask for that password. The hotspot itself has no password.

If nobody is connected to the hotspot for 5 minutes, it turns off. Hold **UP** or **DOWN** to turn it on again.

## Config

USB export writes `tallighty-config-XXX.json` (Wi‑Fi, server, display, and the hotspot name). The file includes the Wi‑Fi password. It does not include the portal password. USB import restores it. First-setup **Restore backup** writes and reads `tallighty-setup.json`: Wi‑Fi, server, and the four saved brightness presets. That setup file does not store the current brightness status. Restore brings back the four presets and leaves the current brightness as it is. The hotspot name in a USB file is ignored, so cloned units do not all advertise the same name. `listener_id` is not exported; each chip keeps its own.

Plug in the ESP32-C3 over USB, then:

```bash
./scripts/export-device-config.sh
```

USB serial (`export`). Pass `--port` when auto-detect is not the right device.

To apply that file over USB, the script copies it to `firmware/L/data/import-config.json` (S: `firmware/S/data/import-config.json`) and flashes. On boot, firmware applies it once (same rules as first-setup Restore backup), then deletes it. On failure it writes `/import-config.failed`.

```bash
./scripts/flash-with-config.sh /path/to/tallighty-config-XXXXXX.json
# S board: --sku S
# XIAO: -e xiao     settings only, app already current: --fs-only
```

That staging file is gitignored. Do not commit it.

[`web-config/`](web-config/) follows the same stepwise first setup, then the control page with the 4 brightness presets. It does not flash firmware.

## Controls

The PCB is mounted upside down. Short **UP** lowers the camera number. Short **DOWN** raises it. Numbers run from 1 to 9 and do not wrap.

| Action | How |
|--------|-----|
| Camera −1 | Short **UP** |
| Camera +1 | Short **DOWN** |
| Next brightness preset (20/40/60/80%) | Short **SET** |
| Hide or show the number | Hold **SET** |
| Toggle hotspot | Hold **UP** or **DOWN** |
| Factory reset | Hold **UP** + **DOWN** until the red ring from the corner finishes |

Rotation and swapping the two faces are in the portal. Four brightness presets (20%, 40%, 60%, 80%) share one mix: the operator face stays dimmer than the talent face, and the number stays brighter than the background. The portal sliders set that mix. Short **SET** cycles the four levels.

## Feedback

Reach me at **Work@rioli.net**.

- [Tally Arbiter](https://github.com/josephdadams/TallyArbiter)
- [Tally Arbiter overview (YouTube)](https://www.youtube.com/watch?v=F_Y8Rflo8cY)

## Acknowledgements

- [Readme.so](https://github.com/octokatherine/readme.so)
- [GurgleApps LED Matrix Tool](https://gurgleapps.com/tools/matrix)

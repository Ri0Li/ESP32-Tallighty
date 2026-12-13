![Logo](assets/images/banner.svg)

# ESP32 Tallighty

ESP32 Tallighty is a wireless tally light for live production. It connects to [Tally Arbiter](https://github.com/josephdadams/TallyArbiter) and shows program/preview status and the camera number on two back-to-back 8×8 LED displays.

- Socket.IO link to Tally Arbiter
- Three buttons, no menu
- Captive portal for Wi‑Fi and server settings
- Export / upload JSON to clone settings; the [config site](web-config/) edits that JSON only
- Wi‑Fi OTA for firmware and the setup UI (LittleFS)
- Swap camera / talent screen sides

Hold **SET** for about 5 seconds to switch **Tally** and **Fill light**. The portal and the config site do not switch mode.

## Hardware

ESP32-C3 SuperMini (through-hole module). The firmware also targets the Seeed XIAO ESP32-C3. Two 8×8 WS2812B matrices, wired through JST-XH on the PCB. Gerbers are in [`hardware/pcb`](hardware/pcb); KiCad sources are in [`hardware/kicad`](hardware/kicad). Surface-mount and through-hole soldering.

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

## Build and flash

Install [PlatformIO](https://platformio.org/) and work from [`firmware`](firmware). SuperMini below. XIAO: `-e esp32-c3-devkitm-1`, no `-c`. Bins: `.pio/build/c3-mini/` (XIAO: `.pio/build/esp32-c3-devkitm-1/`). [`partitions_ota.csv`](firmware/partitions_ota.csv): two 1.5 MB app slots, ~896 KB LittleFS. A `huge_app` unit needs one full USB flash before Wi‑Fi OTA.

```bash
cd firmware
pio run -c platformio.c3-mini.ini -e c3-mini            # firmware.bin
pio run -c platformio.c3-mini.ini -e c3-mini -t buildfs # littlefs.bin
pio run -c platformio.c3-mini.ini -e c3-mini -t upload
pio run -c platformio.c3-mini.ini -e c3-mini -t uploadfs
```

`uploadfs` once, and after [`firmware/data/index.html`](firmware/data/index.html) changes. Portal (`http://192.168.4.1` or the LAN IP): **Update firmware** = `firmware.bin`, **Update UI** = `littlefs.bin`; reboots. `upload` and OTA leave NVS. OTA is open on the LAN.

Erase NVS only (PlatformIO's Python, not `pio pkg exec esptool.py`): `~/.platformio/penv/bin/python -m esptool --chip esp32c3 erase-region 0x9000 0x5000`

Whole flash, then `upload` and `uploadfs`: `cd firmware && pio run -c platformio.c3-mini.ini -e c3-mini -t erase`. XIAO: `cd firmware && pio run -e esp32-c3-devkitm-1 -t erase`. A wipe restores password `tsXXXXXX`; the name `Tallighty-Setup-XXXXXX` stays (chip MAC). **UP** + **DOWN** ~3s does the same without USB.

## Setup

Join `Tallighty-Setup-XXXXXX` (password `ts` + those six digits; change it under **Hotspot**). Open `http://192.168.4.1` (fill light: `/fill`). Set Wi‑Fi and the Tally Arbiter IP, then assign the listener to a camera.

## Config

**Export** in the portal downloads `tallighty-config-XXXXXX.json` (Wi‑Fi, hotspot password, server, display, fill light — passwords included). **Upload** restores it (`POST /config/import`). `listener_id` is not exported; each chip keeps its own.

Plug in the ESP32-C3 over USB, then:

```bash
./scripts/export-device-config.sh
```

USB serial (`export`). Pass `--port` when auto-detect is not the right device.

To apply that file over USB, the script copies it to `firmware/data/import-config.json` and flashes. On boot, firmware applies it once (same rules as portal Upload), then deletes it. On failure it writes `/import-config.failed`.

```bash
./scripts/flash-with-config.sh /path/to/tallighty-config-XXXXXX.json
# XIAO: -e xiao     settings only, app already current: --fs-only
```

That staging file is gitignored. Do not commit it.

[`web-config/`](web-config/) edits the same JSON (Wi‑Fi, display, fill light). It does not flash firmware or switch Fill light and Tally — hold **SET** on the device for that. Deploy notes: [`web-config/README.md`](web-config/README.md).

## Controls

Hold **SET** for about 5 seconds to switch **Tally** and **Fill light**. Hold **UP** + **DOWN** for about 3 seconds for factory reset (matrices pulse red, then solid red, then reboot).

**Tally**

| Action | How |
|--------|-----|
| Camera ±1 | Short **UP** / **DOWN** |
| Rotate ±90° | Double-click **UP** / **DOWN** |
| Hide / show camera number | Short **SET** |
| Flip Operator / Talent screens | Double-click **SET** |
| Toggle setup hotspot | Hold **UP** or **DOWN** ~1.5s |
| Brightness | Portal **Brightness** sliders (operator / talent text and background) |

**Fill light**

| Action | How |
|--------|-----|
| Lit faces | Short **SET**: both → Talent → Operator → off |
| Brightness | Hold **UP** / **DOWN** (0–100%, full range; tally brightness tops out near 60%) |
| Colour | Short **UP** / **DOWN** (white, warm white, red, orange, yellow, green, cyan, blue, magenta) |
| Back to Tally | Hold **SET** ~5s |

Effects are set in the portal or JSON only: breathe, colour wash, strobe, pulse, lightning, fire, candle, paparazzi, police, ambulance. They keep the selected colour, except police, ambulance, and colour wash.

## Feedback

Reach me at **Work@rioli.net**.

- [Tally Arbiter](https://github.com/josephdadams/TallyArbiter)
- [Tally Arbiter overview (YouTube)](https://www.youtube.com/watch?v=F_Y8Rflo8cY)

## Acknowledgements

- [Readme.so](https://github.com/octokatherine/readme.so)
- [GurgleApps LED Matrix Tool](https://gurgleapps.com/tools/matrix)

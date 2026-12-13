![Logo](assets/images/banner.svg)

# ESP32 Tallighty
ESP32 Tallighty is a wireless tally light for live production. It connects to [Tally Arbiter](https://github.com/josephdadams/TallyArbiter) and shows program/preview status and camera number on two back-to-back 8×8 LED displays.

## Features
- Connects to [Tally Arbiter](https://github.com/josephdadams/TallyArbiter) over Socket.IO
- Dual 8×8 LED displays (program red, preview green, camera number)
- On-device menu with three buttons
- Captive-portal setup for Wi‑Fi and server settings
- Wi‑Fi OTA for firmware and LittleFS (setup UI) from the captive portal
- Browser USB flasher at [tallighty.rioli.app](https://tallighty.rioli.app) ([Cloudflare Workers Builds](https://developers.cloudflare.com/workers/ci-cd/builds/) rebuilds SuperMini bins on push; you can still build bins locally for OTA)
- Swap camera / talent screen sides to match your rig (menu follows the operator side)

## To Get Started

### Hardware
To build this project, you will need the following components:

| Reference | Value | Qty | Footprint |
|-----------|-------|-----|-----------|
| C1,C2 | 100n | 2 | Capacitor_SMD:C_1206_3216Metric |
| D1,D2 | WS2812B | 2 | Connector_JST:JST_XH_B3B-XH-A_1x03_P2.50mm_Vertical |
| H1,H2,H3,H4 | MountingHole_Pad | 4 | MountingHole:MountingHole_2.2mm_M2_Pad_Via |
| R1,R2,R3,R4,R5,R6 | 100 | 6 | Resistor_SMD:R_1206_3216Metric |
| SW1,SW2,SW3 | SW_Push | 3 | Button_Switch_THT:SW_Tactile_SKHH_Angled |
| U1 | ESP32-C3_SUPERMINI_TH | 1 | ESP32-C3_SUPERMINI_TH:MODULE_ESP32-C3_SUPERMINI_TH |

* **Microcontroller:** ESP32-C3 SuperMini (through-hole module). The firmware also targets the Seeed XIAO ESP32-C3.
* **LED matrices:** Two 8×8 WS2812B panels, wired through JST-XH connectors on the PCB.
* **PCB:** Gerbers are in [`hardware/pcb`](hardware/pcb). KiCad sources are in [`hardware/kicad`](hardware/kicad). Compatible with any standard PCB fabrication service.

> **Note:** This design requires surface-mount and through-hole soldering.

#### Pinout (firmware defaults)
| Function | GPIO |
|----------|------|
| Button UP | 0 |
| Button SET | 1 |
| Button DOWN | 3 |
| Camera matrix data | 21 |
| Talent matrix data | 20 |

### Software

Install [PlatformIO](https://platformio.org/), then work from the [`firmware`](firmware) directory.

Flash uses a **dual OTA** partition table ([`firmware/partitions_ota.csv`](firmware/partitions_ota.csv)): two 1.5 MB app slots + ~896 KB LittleFS. Units previously flashed with `huge_app` need **one full USB flash** (app + filesystem) before Wi‑Fi OTA works.

#### Build `.bin` files

**ESP32-C3 SuperMini**

```bash
cd firmware
pio run -c platformio.c3-mini.ini -e c3-mini
# → .pio/build/c3-mini/firmware.bin
pio run -c platformio.c3-mini.ini -e c3-mini -t buildfs
# → .pio/build/c3-mini/littlefs.bin
```

**Seeed XIAO ESP32-C3**

```bash
cd firmware
pio run -e esp32-c3-devkitm-1
# → .pio/build/esp32-c3-devkitm-1/firmware.bin
pio run -e esp32-c3-devkitm-1 -t buildfs
# → .pio/build/esp32-c3-devkitm-1/littlefs.bin
```

| File | Use |
|------|-----|
| `firmware.bin` | App image — portal **Update firmware**, or CLI `upload` |
| `littlefs.bin` | Setup UI filesystem — portal **Update UI**, or CLI `uploadfs` |
| `bootloader.bin`, `partitions.bin` | Produced by `pio run`; used by the web flasher |
| `boot_app0.bin` | From the Arduino-ESP32 package; copied by `prepare_web_flasher.py` |

#### Flash over USB (CLI)

**ESP32-C3 SuperMini**

```bash
cd firmware
pio run -c platformio.c3-mini.ini -e c3-mini -t upload
pio run -c platformio.c3-mini.ini -e c3-mini -t uploadfs
```

**Seeed XIAO ESP32-C3**

```bash
cd firmware
pio run -e esp32-c3-devkitm-1 -t upload
pio run -e esp32-c3-devkitm-1 -t uploadfs
```

`uploadfs` is required once, or again after changing [`firmware/data/index.html`](firmware/data/index.html).

#### Flash over USB (browser)

Open **[tallighty.rioli.app](https://tallighty.rioli.app)** in **Chrome / Edge**, connect the ESP32-C3 by USB, and **Install**. The site is updated automatically when `firmware/` or `web-flasher/` changes land on your production branch via **Cloudflare Workers Builds** (Git-connected Worker `tallighty-flasher`). Connect this repository in the Cloudflare dashboard, set the build root to **`web-flasher`**, build command **`npm run build`**, and deploy command **`npx wrangler deploy`**. See [`web-flasher/README.md`](web-flasher/README.md) for details. Local alternative: build bins, then `cd web-flasher && npm run deploy`.

#### Wi‑Fi OTA (captive / setup portal)

Build `firmware.bin` / `littlefs.bin` yourself (above). With the device on Wi‑Fi (or the setup hotspot), open the portal (`http://192.168.4.1` or the device LAN IP). In **Firmware**:

- Upload `firmware.bin` → **Update firmware**
- Upload `littlefs.bin` → **Update UI**

The unit reboots after a successful update. OTA endpoints are open on the LAN (same trust model as the rest of the portal).

On first boot (or when Wi‑Fi / server settings are missing), join the `Tallighty-Setup-XXXXXX` hotspot (default password `13051368`, changeable in the portal **Hotspot** section) and open `http://192.168.4.1`. Connect to your Wi‑Fi and enter your Tally Arbiter server IP. In Tally Arbiter, assign the listener to a camera device — the unit shows that camera number and reacts to program/preview buses.

#### On-device controls
| Action | How |
|--------|-----|
| Open menu | Hold **SET** for 2 seconds |
| Change menu item | **UP** / **DOWN** |
| Edit camera number | Select **CAM**, **SET** to edit; **UP** / **DOWN** to change; short **SET** to save (back to menu); hold **SET** 2s to cancel (back to menu) |
| Edit text brightness | Select the text icon, **SET** to edit; **UP** −5% / **DOWN** +5% (hold 1s for faster repeat); **SET** to save (back to menu) |
| Edit background brightness | Select the background icon, **SET** to edit; **UP** −5% / **DOWN** +5% (hold 1s for faster repeat); **SET** to save (back to menu) |
| Swap camera / talent screens | Select the swap icon in the menu, press **SET** to toggle |
| Toggle setup hotspot | Select **Hotspot** in the menu, press **SET** |
| Factory reset | Hold **UP** + **SET** + **DOWN** together for ~3 seconds (both matrices pulse red, then solid red and reboot) |

## FAQ

### Did you use AI?

Yes. I used Cursor to write the code and this README.

## Feedback
If you have any feedback, please reach out to me at **Work@rioli.net**

## Related
- [Tally Arbiter Github](https://github.com/josephdadams/TallyArbiter)
- [Tally Arbiter overview (YouTube)](https://www.youtube.com/watch?v=F_Y8Rflo8cY)


## Acknowledgements
- [Readme.so Github](https://github.com/octokatherine/readme.so)
- [GurgleApps LED Matrix Tool](https://gurgleapps.com/tools/matrix)
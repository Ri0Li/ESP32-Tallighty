![Logo](assets/images/banner.svg)

# ESP32 Tallighty
ESP32 Tallighty is a wireless tally light for live production. It connects to [Tally Arbiter](https://github.com/josephdadams/TallyArbiter) and shows program/preview status and camera number on two back-to-back 8×8 LED displays.

<!-- ![App Screenshot](assets/images/Screenshot_1.png) -->

## Features
- Connects to [Tally Arbiter](https://github.com/josephdadams/TallyArbiter) over Socket.IO
- Dual 8×8 LED displays (program red, preview green, camera number)
- On-device menu with three buttons
- Captive-portal setup for Wi‑Fi and server settings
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
1. Install [PlatformIO](https://platformio.org/).
2. Open the [`firmware`](firmware) directory and build for your board:
   - **ESP32-C3 SuperMini:** `pio run -c platformio.c3-mini.ini -e c3-mini -t upload`
   - **Seeed XIAO ESP32-C3:** `pio run -e esp32-c3-devkitm-1 -t upload`
3. Upload the LittleFS setup page (required once, or after changing [`firmware/data/index.html`](firmware/data/index.html)):
   - SuperMini: `pio run -c platformio.c3-mini.ini -e c3-mini -t uploadfs`
   - XIAO: `pio run -e esp32-c3-devkitm-1 -t uploadfs`
4. Power the device. On first boot (or when Wi‑Fi / server settings are missing), join the `Tallighty-Setup-XXXXXX` hotspot (password `13051368`) and open `http://192.168.4.1`.
5. In the setup portal, connect to your Wi‑Fi network and enter your Tally Arbiter server IP address.
6. In Tally Arbiter, assign the listener to a camera device. The unit displays that camera number and reacts to program/preview buses.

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

## Roadmap
- Banner artwork for `assets/images/banner.svg`

## FAQ
- #### Did you use AI?
Yes, I used Cursor to fix my grammar and layout of this README.md file.

- #### Which Tally Arbiter version is supported?
The firmware speaks Tally Arbiter’s Socket.IO API (default port `4455`). Use a current Tally Arbiter release and point the device at the server’s LAN IP.


## Feedback
If you have any feedback, please reach out to me at **Work@rioli.net**

## Related
- [Tally Arbiter](https://github.com/josephdadams/TallyArbiter)
- [Tally Arbiter overview (YouTube)](https://www.youtube.com/watch?v=F_Y8Rflo8cY)
- [GurgleApps LED Matrix Tool](https://gurgleapps.com/tools/matrix)

## Acknowledgements
 - [Readme.so Github](https://github.com/octokatherine/readme.so)
 - [Tally Arbiter](https://github.com/josephdadams/TallyArbiter)
 - [Adafruit NeoMatrix](https://github.com/adafruit/Adafruit_NeoMatrix)

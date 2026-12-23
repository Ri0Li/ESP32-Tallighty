#!/usr/bin/env python3
"""Serve the Tallighty captive portal on localhost with stub device APIs."""
from __future__ import annotations

import argparse
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

REPO_ROOT = Path(__file__).resolve().parent.parent
PORT = 8765
ROOT = (REPO_ROOT / "firmware" / "L" / "data").resolve()

PRESET_SCALES = [20, 40, 60, 80]
MIX_KEYS = (
    ("camTextBrightness", "cam_text_brightness", 40),
    ("camBgBrightness", "cam_bg_brightness", 15),
    ("talTextBrightness", "tal_text_brightness", 75),
    ("talBgBrightness", "tal_bg_brightness", 32),
)


def scaled_mix(scale: int) -> dict:
    return {key: int(round(default * scale / 100)) for key, _form, default in MIX_KEYS}


def default_presets() -> list:
    return [scaled_mix(scale) for scale in PRESET_SCALES]


STATE = {
    "hasPassword": False,
    "password": "",
    "authed": True,
    "camera": 1,
    "ssid": "",
    "wifiPass": "",
    "server": "",
    "camTextBrightness": 24,
    "camBgBrightness": 9,
    "talTextBrightness": 45,
    "talBgBrightness": 19,
    "brightnessPreset": 2,
    "presets": default_presets(),
    "rotation": 0,
    "screenSwap": False,
    "hideCameraNumber": False,
    "apSsid": "Tally-042",
    "factorySsid": "Tally-042",
    "stationIp": "192.168.1.50",
}


def apply_live_mix(mix: dict) -> None:
    for key, _form, _default in MIX_KEYS:
        STATE[key] = int(mix[key])


def live_mix() -> dict:
    return {key: int(STATE[key]) for key, _form, _default in MIX_KEYS}


def recall_preset(index: int) -> None:
    index = min(3, max(0, index))
    STATE["brightnessPreset"] = index
    apply_live_mix(STATE["presets"][index])


def store_live_into_preset(index: int) -> None:
    index = min(3, max(0, index))
    STATE["brightnessPreset"] = index
    STATE["presets"][index] = live_mix()


def form(body: bytes) -> dict:
    parsed = parse_qs(body.decode("utf-8", "replace"), keep_blank_values=True)
    return {key: values[-1] if values else "" for key, values in parsed.items()}


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt: str, *args) -> None:
        print("[portal]", fmt % args, flush=True)

    def send_json(self, payload, status=200) -> None:
        raw = json.dumps(payload).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def send_text(self, text, status=200) -> None:
        raw = text.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        if path == "/session":
            authed = (not STATE["hasPassword"]) or ("tl=ok" in self.headers.get("Cookie", ""))
            self.send_json({"hasPassword": STATE["hasPassword"], "authed": authed})
            return
        if path == "/display-state":
            authed = (not STATE["hasPassword"]) or ("tl=ok" in self.headers.get("Cookie", ""))
            if STATE["hasPassword"] and not authed:
                self.send_json({"locked": True, "hasPassword": True})
                return
            self.send_json({
                "locked": False,
                "hasPassword": STATE["hasPassword"],
                "camera": STATE["camera"],
                "cameraMin": 1,
                "cameraMax": 9,
                "ssid": STATE["ssid"],
                "wifiPassSet": bool(STATE["wifiPass"]),
                "wifiPass": STATE["wifiPass"],
                "server": STATE["server"],
                "camTextBrightness": STATE["camTextBrightness"],
                "camBgBrightness": STATE["camBgBrightness"],
                "talTextBrightness": STATE["talTextBrightness"],
                "talBgBrightness": STATE["talBgBrightness"],
                "brightnessPreset": STATE["brightnessPreset"],
                "presetScales": PRESET_SCALES,
                "presets": STATE["presets"],
                "rotation": STATE["rotation"],
                "screenSwap": STATE["screenSwap"],
                "hideCameraNumber": STATE["hideCameraNumber"],
                "version": "dev",
                "apSsid": STATE["apSsid"],
                "factorySsid": STATE["factorySsid"],
                "apSuffix": "042",
                "stationConnected": bool(STATE["ssid"]),
                "stationIp": STATE["stationIp"] if STATE["ssid"] else "",
            })
            return
        if path == "/scan":
            self.send_json({"networks": ["Studio", "Gallery"]})
            return
        if path == "/devices":
            self.send_json([
                {"id": "cam1", "name": "Cam 1", "number": 1},
                {"id": "cam2", "name": "Cam 2", "number": 2},
            ])
            return
        rel = "index.html" if path in ("/", "/index.html") else path.lstrip("/")
        file_path = (ROOT / rel).resolve()
        if not str(file_path).startswith(str(ROOT)) or not file_path.is_file():
            self.send_text("Not found.", 404)
            return
        data = file_path.read_bytes()
        if file_path.suffix == ".css":
            kind = "text/css; charset=utf-8"
        elif file_path.suffix == ".js":
            kind = "application/javascript; charset=utf-8"
        else:
            kind = "text/html; charset=utf-8"
        self.send_response(200)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        length = int(self.headers.get("Content-Length", "0") or 0)
        raw = self.rfile.read(length)
        fields = form(raw)
        if path == "/portal-login":
            if fields.get("pass") != STATE["password"]:
                self.send_text("Wrong password.", 401)
                return
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Set-Cookie", "tl=ok; Path=/")
            body = b"OK"
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path == "/portal-password":
            if fields.get("pass") != fields.get("pass2"):
                self.send_text("Use 4–32 characters, typed the same way twice.", 400)
                return
            STATE["password"] = fields["pass"]
            STATE["hasPassword"] = True
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Set-Cookie", "tl=ok; Path=/")
            body = "Password saved.".encode()
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if path == "/reset-rotation":
            STATE["rotation"] = 0
            STATE["screenSwap"] = False
            self.send_text("Rotation reset.")
            return
        if path == "/save-wifi":
            new_ssid = fields.get("ssid", "")
            new_pass = fields.get("pass", "")
            if not new_pass and new_ssid == STATE["ssid"] and STATE["wifiPass"]:
                new_pass = STATE["wifiPass"]
            STATE["ssid"] = new_ssid
            STATE["wifiPass"] = new_pass
            self.send_text("Wi-Fi settings saved. Reconnecting...")
            return
        if path == "/save-server":
            STATE["server"] = fields.get("server", "")
            self.send_text("Tally server setting saved.")
            return
        if path == "/save-hotspot":
            STATE["apSsid"] = fields.get("ap_ssid", STATE["apSsid"])
            self.send_text("Hotspot name saved.")
            return
        if path in ("/preview-display", "/save-display", "/save-preset"):
            STATE["camera"] = int(fields.get("camera") or STATE["camera"])
            preset = int(fields.get("brightness_preset") or STATE["brightnessPreset"])
            preset = min(3, max(0, preset))
            STATE["hideCameraNumber"] = fields.get("hide_camera_number") == "1"
            STATE["rotation"] = int(fields.get("rotation") or 0)
            STATE["screenSwap"] = fields.get("screen_swap") == "1"
            if path == "/preview-display" and fields.get("recall_preset") == "1":
                recall_preset(preset)
            else:
                STATE["brightnessPreset"] = preset
                for key, form_key, _default in MIX_KEYS:
                    if form_key in fields:
                        STATE[key] = int(fields[form_key])
                if path in ("/save-display", "/save-preset"):
                    store_live_into_preset(preset)
            if path == "/save-preset":
                self.send_text("Brightness preset saved.")
            else:
                self.send_text("Display settings saved." if path == "/save-display" else "Display preview updated.")
            return
        if path == "/config/import":
            try:
                doc = json.loads(raw.decode("utf-8"))
            except Exception:
                self.send_text("Invalid JSON.", 400)
                return
            fmt = doc.get("format")
            setup_q = parse_qs(urlparse(self.path).query).get("setup", [""])[0]
            setup_restore = (not STATE["hasPassword"]) or setup_q in ("1", "true")
            if setup_restore:
                if fmt not in ("tallighty-setup", "tallighty-config"):
                    self.send_text("Invalid config format.", 400)
                    return
            elif fmt != "tallighty-config":
                self.send_text("Invalid config format.", 400)
                return
            wifi = doc.get("wifi") if isinstance(doc.get("wifi"), dict) else {}
            server_cfg = doc.get("server") if isinstance(doc.get("server"), dict) else {}
            if "ssid" in wifi:
                STATE["ssid"] = str(wifi.get("ssid") or "")
            if "pass" in wifi:
                STATE["wifiPass"] = str(wifi.get("pass") or "")
            if "ip" in server_cfg:
                STATE["server"] = str(server_cfg.get("ip") or "")
            # Hotspot name is ignored. First-setup restore keeps current brightness status.
            preset_source = None
            if setup_restore:
                if isinstance(doc.get("presets"), list):
                    preset_source = doc.get("presets")
                elif isinstance(doc.get("display"), dict) and isinstance(doc["display"].get("presets"), list):
                    preset_source = doc["display"].get("presets")
                if preset_source:
                    presets = default_presets()
                    for index, preset in enumerate(preset_source[:4]):
                        if not isinstance(preset, dict):
                            continue
                        slot = index
                        level = preset.get("level")
                        if level in PRESET_SCALES:
                            slot = PRESET_SCALES.index(level)
                        presets[slot] = {
                            key: int(preset.get(key, presets[slot][key]))
                            for key, _form, _default in MIX_KEYS
                        }
                    STATE["presets"] = presets
            if not setup_restore and isinstance(doc.get("display"), dict):
                display = doc["display"]
                if "camera" in display:
                    STATE["camera"] = int(display["camera"])
                if "camTextBrightness" in display:
                    STATE["camTextBrightness"] = int(display["camTextBrightness"])
                if "camBgBrightness" in display:
                    STATE["camBgBrightness"] = int(display["camBgBrightness"])
                if "talTextBrightness" in display:
                    STATE["talTextBrightness"] = int(display["talTextBrightness"])
                if "talBgBrightness" in display:
                    STATE["talBgBrightness"] = int(display["talBgBrightness"])
                if "brightnessPreset" in display:
                    STATE["brightnessPreset"] = min(3, max(0, int(display["brightnessPreset"])))
                if isinstance(display.get("presets"), list) and display["presets"]:
                    presets = default_presets()
                    for index, preset in enumerate(display["presets"][:4]):
                        if isinstance(preset, dict):
                            presets[index] = {
                                key: int(preset.get(key, presets[index][key]))
                                for key, _form, _default in MIX_KEYS
                            }
                    STATE["presets"] = presets
                    recall_preset(STATE["brightnessPreset"])
                if "rotation" in display:
                    STATE["rotation"] = int(display["rotation"])
                if "screenSwap" in display:
                    STATE["screenSwap"] = bool(display["screenSwap"])
                if "hideCameraNumber" in display:
                    STATE["hideCameraNumber"] = bool(display["hideCameraNumber"])
            self.send_text("Config imported.")
            return
        if path == "/finish-setup":
            if not STATE["hasPassword"]:
                self.send_text("Set a settings password first.", 400)
                return
            if not STATE["ssid"] or not STATE["server"]:
                self.send_text("Wi-Fi name and Tally Arbiter computer address are required.", 400)
                return
            self.send_text("Setup finished.")
            return
        if path == "/finish-configuration":
            self.send_json({
                "stationConnected": True,
                "stationIp": STATE["stationIp"],
                "apSsid": STATE["apSsid"],
            })
            return
        if path == "/reset-all-settings":
            STATE["hasPassword"] = False
            STATE["password"] = ""
            STATE["ssid"] = ""
            STATE["wifiPass"] = ""
            STATE["server"] = ""
            STATE["apSsid"] = STATE["factorySsid"]
            self.send_text("Settings cleared. Restarting...")
            return
        self.send_text("Not found.", 404)


def main() -> None:
    global ROOT
    parser = argparse.ArgumentParser(description="Serve the Tallighty captive portal on localhost.")
    parser.add_argument("--sku", choices=("L", "S", "l", "s"), default="L", help="Board firmware portal to preview (default: L)")
    args = parser.parse_args()
    sku = args.sku.upper()
    ROOT = (REPO_ROOT / "firmware" / sku / "data").resolve()
    if not ROOT.is_dir():
        raise SystemExit(f"Portal files not found: {ROOT}")
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    print(f"Portal preview ({sku}): http://127.0.0.1:{PORT}/", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Serve the Tallighty captive portal on localhost with stub device APIs."""
from __future__ import annotations

import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

ROOT = Path(__file__).resolve().parent.parent / "firmware" / "data"
PORT = 8765

STATE = {
    "hasPassword": False,
    "password": "",
    "authed": True,
    "camera": 1,
    "ssid": "",
    "wifiPass": "",
    "server": "",
    "camTextBrightness": 40,
    "camBgBrightness": 15,
    "talTextBrightness": 75,
    "talBgBrightness": 32,
    "brightnessPreset": 1,
    "rotation": 0,
    "screenSwap": False,
    "hideCameraNumber": False,
    "apSsid": "Tally-042",
    "factorySsid": "Tally-042",
    "stationIp": "192.168.1.50",
}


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
                "server": STATE["server"],
                "camTextBrightness": STATE["camTextBrightness"],
                "camBgBrightness": STATE["camBgBrightness"],
                "talTextBrightness": STATE["talTextBrightness"],
                "talBgBrightness": STATE["talBgBrightness"],
                "brightnessPreset": STATE["brightnessPreset"],
                "presetScales": [30, 60, 100],
                "rotation": STATE["rotation"],
                "screenSwap": STATE["screenSwap"],
                "hideCameraNumber": STATE["hideCameraNumber"],
                "version": "dev",
                "apSsid": STATE["apSsid"],
                "factorySsid": STATE["factorySsid"],
                "apSuffix": "042",
                "stationConnected": True,
                "stationIp": STATE["stationIp"],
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
        if path == "/config/export":
            body = json.dumps({"format": "tallighty-config", "version": 2, "wifi": {"ssid": STATE["ssid"], "pass": STATE["wifiPass"]}, "hotspot": {"ssid": STATE["apSsid"]}, "server": {"ip": STATE["server"]}}).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        rel = "index.html" if path in ("/", "/index.html") else path.lstrip("/")
        file_path = (ROOT / rel).resolve()
        if not str(file_path).startswith(str(ROOT)) or not file_path.is_file():
            self.send_text("Not found.", 404)
            return
        data = file_path.read_bytes()
        kind = "text/css; charset=utf-8" if file_path.suffix == ".css" else "text/html; charset=utf-8"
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
            STATE["ssid"] = fields.get("ssid", "")
            STATE["wifiPass"] = fields.get("pass", "")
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
        if path in ("/preview-display", "/save-display"):
            STATE["camera"] = int(fields.get("camera") or STATE["camera"])
            STATE["brightnessPreset"] = int(fields.get("brightness_preset") or STATE["brightnessPreset"])
            STATE["hideCameraNumber"] = fields.get("hide_camera_number") == "1"
            STATE["rotation"] = int(fields.get("rotation") or 0)
            STATE["screenSwap"] = fields.get("screen_swap") == "1"
            for key, form_key in (
                ("camTextBrightness", "cam_text_brightness"),
                ("camBgBrightness", "cam_bg_brightness"),
                ("talTextBrightness", "tal_text_brightness"),
                ("talBgBrightness", "tal_bg_brightness"),
            ):
                if form_key in fields:
                    STATE[key] = int(fields[form_key])
            self.send_text("Display settings saved." if path == "/save-display" else "Display preview updated.")
            return
        if path == "/config/import":
            self.send_text("Config imported.")
            return
        if path == "/reset-all-settings":
            STATE["hasPassword"] = False
            STATE["password"] = ""
            self.send_text("Settings cleared. Restarting...")
            return
        self.send_text("Not found.", 404)


def main() -> None:
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    print(f"Portal preview: http://127.0.0.1:{PORT}/", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()

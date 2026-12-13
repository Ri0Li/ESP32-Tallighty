#!/usr/bin/env python3
"""Serve firmware/data fill portal on localhost with stub fill APIs."""
from __future__ import annotations

import json
import sys
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from urllib.parse import parse_qs, unquote_plus, urlparse

ROOT = Path(__file__).resolve().parent.parent / "firmware" / "data"
PORT = 8765

STATE = {
    "fillBrightness": 100,
    "fillFaces": 2,
    "fillMode": 0,
    "fillColour": 0,
    "fillRgbR": 255,
    "fillRgbG": 255,
    "fillRgbB": 255,
    "fillFx": 0,
    "fillFxSpeed": 50,
    "fillActive": True,
    "version": "dev",
    "apSuffix": "dev",
}


def apply_form(body: str) -> None:
    data = parse_qs(body, keep_blank_values=True)
    for key, vals in data.items():
        if not vals:
            continue
        v = unquote_plus(vals[0])
        if key == "fill_brightness":
            STATE["fillBrightness"] = int(v)
        elif key == "fill_faces":
            STATE["fillFaces"] = int(v)
        elif key == "fill_mode":
            STATE["fillMode"] = int(v)
        elif key == "fill_fx":
            STATE["fillFx"] = int(v)
        elif key == "fill_fx_speed":
            STATE["fillFxSpeed"] = int(v)
        elif key == "fill_rgb_r":
            STATE["fillRgbR"] = int(v)
        elif key == "fill_rgb_g":
            STATE["fillRgbG"] = int(v)
        elif key == "fill_rgb_b":
            STATE["fillRgbB"] = int(v)


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT), **kwargs)

    def log_message(self, fmt: str, *args) -> None:
        sys.stderr.write("%s - %s\n" % (self.address_string(), fmt % args))

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        if path == "/fill-state":
            payload = json.dumps(STATE).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)
            return
        if path == "/":
            self.send_response(302)
            self.send_header("Location", "/index.html")
            self.end_headers()
            return
        if path == "/fill":
            self.send_response(302)
            self.send_header("Location", "/fill.html")
            self.end_headers()
            return
        super().do_GET()

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        length = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(length).decode("utf-8", errors="replace")
        if path in ("/mode/fill/enter", "/mode/fill/exit"):
            STATE["fillActive"] = path == "/mode/fill/enter"
            payload = json.dumps({"fillActive": STATE["fillActive"]}).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)
            return
        if path in ("/preview-fill", "/save-fill"):
            try:
                apply_form(body)
            except (ValueError, TypeError):
                self.send_error(400, "Invalid form")
                return
            text = b"Fill preview updated." if path == "/preview-fill" else b"Fill settings saved."
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.send_header("Content-Length", str(len(text)))
            self.end_headers()
            self.wfile.write(text)
            return
        self.send_error(404)


def main() -> None:
    port = int(sys.argv[1]) if len(sys.argv) > 1 else PORT
    server = HTTPServer(("0.0.0.0", port), Handler)
    base = f"http://127.0.0.1:{port}"
    print(f"Portal dev server: tally {base}/index.html  fill {base}/fill.html", flush=True)
    server.serve_forever()


if __name__ == "__main__":
    main()
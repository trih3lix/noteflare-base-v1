"""Fake base station for working on the settings page without hardware.

Serves the page straight out of firmware/base_station/web_page.h and answers the same /api/*
calls with made-up data: settings are kept in memory, the preview shows a few keys moving, the
demo button plays a short animation, "Find WLED" and "Load segments" return a pretend WLED.

    python docs/mock_base_server.py        then open http://localhost:8765
    python docs/mock_base_server.py --glasses 25 --pin 1234     a class set, settings locked

Testing helpers: GET /mock/down?s=15 makes every /api/* call fail for 15 s (base unreachable);
reboot, factory reset and restart-causing settings also go quiet for a few seconds, like the real base.
Settings are checked against the same ranges as settings.h, so the page's error messages can be tried.
"""

import argparse
import hashlib
import json
import math
import os
import re
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
PAGE_H = os.path.join(HERE, "..", "firmware", "base_station", "web_page.h")

CFG = {
    "mode": 0, "midi_ch": 0, "ctl_ch": 0, "pin": "", "sustain": True, "drum_chs": 512, "map": "", "bend_range": 2,
    "pressure": True, "mod_sparkle": True, "beat_level": 100, "wifi_ssid": "", "wifi_pass": "",
    "ap_pass": "", "ap_always": True, "hostname": "noteflare", "wled_host": "", "led_start": 0,
    "led_count": 60, "reverse": False, "matrix_w": 0, "matrix_style": 0, "matrix_wiring": 0, "matrix_flip": False, "matrix_scroll": 12, "note_low": 48, "note_high": 72, "layout": 0, "fold": True,
    "effect": 0, "palette": 0, "color": "#FF5000", "palette_black": 5, "status_led": 0, "color_black": "#7A3CFF", "background": "#000000", "brightness": 180, "glasses_bright": 255,
    "fade_ms": 400, "spread": 3, "speed": 60, "idle_sec": 30, "wifi_pass_set": False,
}
RESTART_KEYS = {"mode", "wifi_ssid", "wifi_pass", "ap_pass", "ap_always", "hostname"}
STATE = {"demo_at": 0.0, "learn": 0, "test_until": 0.0, "blackout": False, "map_learn": -1, "rev": 0,
         "down_until": 0.0, "glasses": 3}
# (lo, hi) for numbers, (min, max) length for text, as in settings.h FIELDS
RANGES = {"mode": (0, 2), "status_led": (0, 2), "midi_ch": (0, 16), "ctl_ch": (0, 16), "drum_chs": (0, 65535),
          "bend_range": (0, 24), "beat_level": (0, 255), "wifi_ssid": (0, 32), "wifi_pass": (0, 63),
          "ap_pass": (8, 63), "hostname": (1, 24), "pin": (0, 8), "map": (0, 400), "wled_host": (0, 63),
          "led_start": (0, 9999), "led_count": (1, 1200), "matrix_w": (0, 1200), "matrix_style": (0, 2), "matrix_wiring": (0, 3), "matrix_scroll": (2, 60), "note_low": (0, 127), "note_high": (0, 127),
          "layout": (0, 1), "effect": (0, 4), "palette": (0, 4), "palette_black": (0, 5), "brightness": (0, 255), "glasses_bright": (10, 255),
          "fade_ms": (0, 5000), "spread": (0, 50), "speed": (5, 255), "idle_sec": (0, 3600)}


def glasses():
    """A made-up class set: battery levels spread out, a couple low, one on USB, one heard a while ago."""
    out = []
    for i in range(STATE["glasses"]):
        pct = (97 - i * 37) % 100
        out.append({"id": "%04X" % ((0xEF04 + i * 0x111) & 0xFFFF), "pct": pct, "mv": 3300 + pct * 9, "usb": i % 7 == 3,
                    "low": pct < 15, "rssi": -45 - (i * 7) % 40, "base_rssi": -44 - (i * 5) % 42, "fw": "1.3", "loss": 8 if i % 9 == 4 else 0, "ota": ota_tag(i),
                    "age": 6 if i % 11 == 5 else 1, "kind": "glasses"})
    # plus one Urchin pendant and one cuff (NoteFlare 1.5 lists every kind of ESP-NOW client)
    out.append({"id": "7C2A", "kind": "urchin", "pct": 64, "mv": 3880, "usb": False, "low": False, "rssi": -52,
                "base_rssi": -50, "fw": "1.2", "loss": 0, "ota": "", "age": 2})
    out.append({"id": "51B0", "kind": "cuff", "pct": 12, "mv": 3420, "usb": False, "low": True, "rssi": -61,
                "base_rssi": -63, "fw": "1.0", "loss": 0, "ota": "", "age": 1})
    return out


OTA = {"glasses_size": 0, "glasses_md5": "", "glasses_fw": "", "offer_until": 0, "offer_at": 0}


def ota_json():
    left = max(0, int(OTA["offer_until"] - time.time()))
    return {"slot": "app1", "glasses_size": OTA["glasses_size"], "glasses_md5": OTA["glasses_md5"],
            "glasses_fw": OTA["glasses_fw"], "offer_s": left, "error": ""}


def ota_tag(i):
    """While an offer is open, pairs pick it up one by one (about every 3 s)."""
    if not OTA["offer_until"] or not OTA["glasses_md5"]:
        return ""
    return OTA["glasses_md5"][:4] if (time.time() - OTA["offer_at"]) / 3 > i else ""


def go_down(seconds):
    STATE["down_until"] = time.time() + seconds


def page():
    src = open(PAGE_H, encoding="utf-8").read()
    return re.search(r'R"HTML\((.*)\)HTML"', src, re.S).group(1)


def frame():
    n = int(CFG["led_count"])
    w = int(CFG["matrix_w"])
    if w >= 2 and n // w >= 2:   # matrix: the picture row by row from the top, as the base sends it
        return matrix_frame(w, n // w)
    px = [[0, 0, 0] for _ in range(n)]
    t = time.time()
    if t < STATE["test_until"]:
        for i in range(n):
            px[i] = [0, 0, 200] if i % 10 == 0 else [40, 40, 40]
        px[0], px[-1] = [0, 255, 0], [255, 0, 0]
    else:
        demo = t - STATE["demo_at"]
        keys = [int((t * 3) % 25)] if demo > 7 else [int(demo * 6) % 25, (int(demo * 6) + 4) % 25]
        for k in keys:
            a, b = k * n // 25, (k + 1) * n // 25
            h = (k % 12) / 12
            r, g, bl = (max(0, min(1, abs(h * 6 - 3) - 1)), max(0, min(1, 2 - abs(h * 6 - 2))),
                        max(0, min(1, 2 - abs(h * 6 - 4))))
            for i in range(a, max(b, a + 1)):
                px[i] = [int(255 * r), int(255 * g), int(255 * bl)]
    return "".join("%02x%02x%02x" % tuple(p) for p in px)


def matrix_frame(w, h):
    line = [[0, 0, 0] for _ in range(w)]
    t = time.time()
    if t < STATE["test_until"]:
        px = [[30, 30, 30] for _ in range(w * h)]
        for x in range(w):
            px[x] = [0, 0, 200]
        px[0], px[-1] = [0, 255, 0], [255, 0, 0]
        return "".join("%02x%02x%02x" % tuple(p) for p in px)
    demo = t - STATE["demo_at"]
    keys = [int((t * 3) % 25)] if demo > 7 else [int(demo * 6) % 25, (int(demo * 6) + 4) % 25]
    lv = [0.0] * w
    for j, k in enumerate(keys):
        a, b = k * w // 25, (k + 1) * w // 25
        hue = (k % 12) / 12
        r, g, bl = (max(0, min(1, abs(hue * 6 - 3) - 1)), max(0, min(1, 2 - abs(hue * 6 - 2))),
                    max(0, min(1, 2 - abs(hue * 6 - 4))))
        for i in range(a, max(b, a + 1)):
            line[i] = [int(255 * r), int(255 * g), int(255 * bl)]
            lv[i] = 0.5 + 0.5 * abs(((t * 1.7 + j) % 2) - 1)
    style = int(CFG["matrix_style"])
    px = []
    for y in range(h):
        fb = h - 1 - y
        for x in range(w):
            if style == 0:
                c = 1 if lv[x] * h - fb >= 1 else max(0, lv[x] * h - fb)
                px.append([int(v * c) for v in line[x]])
            elif style == 1:
                k2 = int((t * CFG["matrix_scroll"] / 4 + x) % (h + 3))
                px.append([int(v * (0.875 ** fb)) for v in line[x]] if fb < k2 else [0, 0, 0])
            else:
                px.append(line[x])
    return "".join("%02x%02x%02x" % tuple(p) for p in px)


def status():
    online = CFG["mode"] != 0 and CFG["wifi_ssid"]
    return {
        "mode": CFG["mode"], "net": "online" if online else "hotspot", "ssid": CFG["wifi_ssid"],
        "ip": "192.168.1.77" if online else "0.0.0.0", "rssi": -52, "channel": 6 if online else 1,
        "hotspot": "NoteFlare-5E7C", "wled_ip": "192.168.1.50" if CFG["wled_host"] else "",
        "streaming": time.time() - STATE["demo_at"] < 9, "fps": 50,
        "last_note": 60 + int(time.time()) % 12, "notes": 2, "pedal": False,
        "bpm": 120, "clock": int(time.time()) % 20 < 10, "learn": STATE["learn"],
        "glasses": glasses(), "effect_now": CFG["effect"], "bright_now": CFG["brightness"],
        "uptime": int(time.time() % 100000), "version": "1.6", "ota": ota_json(),
        "locked": bool(CFG["pin"]), "blackout": STATE["blackout"],
        "map_learn": STATE["map_learn"], "cfg_rev": STATE["rev"],
    }


class H(BaseHTTPRequestHandler):
    def send(self, body, ctype="application/json", code=200):
        data = body.encode() if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *a):
        pass

    def do_GET(self):
        u = urlparse(self.path)
        if u.path == "/":
            return self.send(page(), "text/html")
        if u.path == "/mock/down":
            go_down(float(parse_qs(u.query).get("s", ["15"])[0]))
            return self.send("{}")
        if time.time() < STATE["down_until"]:
            return self.send("down", "text/plain", 503)
        if u.path == "/api/config":
            out = dict(CFG, wifi_pass="", ap_pass="")
            return self.send(json.dumps(out))
        if u.path == "/api/status":
            return self.send(json.dumps(status()))
        if u.path == "/api/ota":
            return self.send(json.dumps(ota_json()))
        if u.path == "/api/frame":
            return self.send(frame(), "text/plain")
        if u.path == "/api/discover":
            time.sleep(1)
            return self.send(json.dumps([{"name": "wled-lounge", "ip": "192.168.1.50"}]))
        if u.path == "/api/scan":
            time.sleep(1)
            return self.send(json.dumps({"networks": [{"ssid": "HomeNet", "rssi": -48}, {"ssid": "Neighbour", "rssi": -80}]}))
        if u.path == "/api/wled":
            return self.send(json.dumps({
                "info": {"name": "Lounge", "leds": {"count": 300, "matrix": {"w": 32, "h": 8}}},
                "state": {"seg": [{"id": 0, "start": 0, "stop": 150, "n": "Shelf"},
                                  {"id": 1, "start": 150, "stop": 300, "n": "TV"}]}}))
        self.send("{}", code=404)

    def do_POST(self):
        u = urlparse(self.path)
        n = int(self.headers.get("Content-Length") or 0)
        if u.path in ("/api/ota/base", "/api/ota/glasses"):   # multipart .bin upload, PIN in the query string
            body = self.rfile.read(n)
            if CFG["pin"] and parse_qs(u.query).get("pin", [""])[0] != CFG["pin"]:
                return self.send(json.dumps({"errors": ["Wrong or missing PIN"], "locked": True}), code=403)
            start = body.find(bytes([13, 10, 13, 10])) + 4
            chip = body[start + 12] if len(body) > start + 14 and body[start] == 0xE9 else -1
            want = 9 if u.path.endswith("base") else 5
            if chip != want:
                msg = ("That's the glasses firmware. Use \"Load glasses firmware\" for it." if chip == 5 else
                       "That's the base firmware. Use \"Update the base\" for it." if chip == 9 else
                       "That isn't a firmware file (.bin).")
                return self.send(json.dumps({"error": msg}), code=400)
            if u.path.endswith("base"):
                OTA.update(glasses_size=0, glasses_md5="", glasses_fw="", offer_until=0)
                go_down(6)
                return self.send(json.dumps({"ok": True, "restart": True}))
            m = re.search(rb"PNGLASSES-FW (\d+)\.(\d+)", body)
            OTA.update(glasses_size=len(body) - start - 46, glasses_md5=hashlib.md5(body).hexdigest(),
                       glasses_fw="%s.%s" % (m.group(1).decode(), m.group(2).decode()) if m else "", offer_until=0)
            return self.send(json.dumps(ota_json()))
        form = {k: v[0] for k, v in parse_qs(self.rfile.read(n).decode(), keep_blank_values=True).items()}
        if time.time() < STATE["down_until"]:
            return self.send("down", "text/plain", 503)
        # like pinOk() in net.h: every change needs the PIN, except All notes off
        if u.path != "/api/panic" and CFG["pin"] and form.get("pin") != CFG["pin"]:
            return self.send(json.dumps({"errors": ["Wrong or missing PIN"], "locked": True}), code=403)
        if u.path == "/api/config":
            errors, restart = [], False
            for k, v in form.items():
                if k == "pin":          # the PIN that unlocked this request, not a new one
                    continue
                if k == "new_pin":
                    k = "pin"
                if k not in CFG:
                    continue
                v = v.strip()
                cur, lo_hi = CFG[k], RANGES.get(k)
                if isinstance(cur, bool):
                    CFG[k] = v.lower() in ("1", "true", "on", "yes")
                elif isinstance(cur, int):
                    if not v:
                        errors.append(k + ": empty")
                        continue
                    if not v.isdigit():
                        errors.append(k + ": not a number")
                        continue
                    if lo_hi and not lo_hi[0] <= int(v) <= lo_hi[1]:
                        errors.append("%s: must be %d-%d" % (k, lo_hi[0], lo_hi[1]))
                        continue
                    CFG[k] = int(v)
                elif k in ("color", "color_black", "background"):
                    if not re.fullmatch(r"#?[0-9a-fA-F]{6}", v):
                        errors.append(k + ": use #RRGGBB")
                        continue
                    CFG[k] = "#" + v.lstrip("#").upper()
                else:
                    if lo_hi and len(v) > lo_hi[1]:
                        errors.append("%s: at most %d characters" % (k, lo_hi[1]))
                        continue
                    if lo_hi and len(v) < lo_hi[0]:
                        errors.append("%s: at least %d characters" % (k, lo_hi[0]))
                        continue
                    if k == "pin" and v and not v.isdigit():
                        errors.append("PIN: digits only")
                        continue
                    if k == "hostname" and not re.fullmatch(r"[A-Za-z0-9-]+", v):
                        errors.append("hostname: letters, digits and - only")
                        continue
                    CFG[k] = v
                if k == "wifi_pass" and v:
                    CFG["wifi_pass_set"] = True
                restart |= k in RESTART_KEYS
            STATE["rev"] += 1
            if restart:
                go_down(4)
            return self.send(json.dumps({"errors": errors, "restart": restart}))
        if u.path == "/api/ota/offer":
            if form.get("on") == "1":
                if not OTA["glasses_size"]:
                    return self.send(json.dumps({"error": "Load the glasses firmware first"}), code=400)
                OTA.update(offer_until=time.time() + 1200, offer_at=time.time())
            else:
                OTA["offer_until"] = 0
            return self.send(json.dumps(ota_json()))
        if u.path in ("/api/reboot", "/api/factory"):
            go_down(5)
        if u.path == "/api/maplearn":
            STATE["map_learn"] = int(form.get("f", -1))
        if u.path == "/api/blackout":
            STATE["blackout"] = form.get("on") == "1"
        if u.path == "/api/demo":
            STATE["demo_at"] = time.time()
        if u.path == "/api/test":
            STATE["test_until"] = time.time() + 5
        if u.path == "/api/learn":
            STATE["learn"] = 1
        self.send("{}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description="Fake NoteFlare base for the settings page")
    ap.add_argument("--port", type=int, default=8765)
    ap.add_argument("--glasses", type=int, default=3, help="pairs of glasses to pretend are on (default 3)")
    ap.add_argument("--pin", default="", help="start with this settings PIN (digits)")
    a = ap.parse_args()
    STATE["glasses"], CFG["pin"] = a.glasses, a.pin
    print("mock base on http://localhost:%d" % a.port)
    ThreadingHTTPServer(("127.0.0.1", a.port), H).serve_forever()

#!/usr/bin/env python3
"""Stand-in for the radio when working on the web interface: serves main/www/index.html and answers the API with sample data. Usage: tools/webmock.py [port] [ap|sta] [demo], then open http://127.0.0.1:8765. demo shows the default station list and neutral names, as in the pictures of the documentation. POST /mock?fail=N makes the next N attempts to save the station list fail."""
import json
import os
import re
import struct
import sys
import time
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import parse_qs, urlparse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
AP = (sys.argv[2] if len(sys.argv) > 2 else "ap") == "ap"
DEMO = "demo" in sys.argv[3:]
START = time.time()
with open(os.path.join(ROOT, "main", "board.h"), encoding="utf-8") as header:
    VERSION = re.search(r'#define APP_VERSION\s+"([^"]+)"', header.read()).group(1)

state = {"lang": "en", "bright": 60, "vol": 8, "play": True, "station": 0, "fav": False, "rev": 1, "fail": 0, "try": 0, "ssid": "" if AP else "Heimnetz"}
SLOTS = 70
LIMITS = (23, 63, 255)
EMPTY = ("", "", "", "0")
DEFAULTS = {
    0: ("1LIVE", "1LIVE", "http://wdr-1live-live.icecast.wdr.de/wdr/1live/live/mp3/128/stream.mp3", "1"),
    1: ("SWISS JAZZ", "Radio Swiss Jazz", "http://stream.srg-ssr.ch/m/rsj/mp3_128", "0"),
    2: ("WERKSTATT", "Werkstatt <Test> & \"Co\"", "http://192.168.1.20:8000/werkstatt", "0"),
    4: ("GRÜNE WELLE", "Grüne Welle Süd", "https://radio.example/gruen?a=1&b=2", "1"),
    5: ("LANGER NAME", "Der Sender mit dem längsten Namen, der hier gerade noch passt!", "http://radio.example/lang", "0"),
    11: ("OHNELEERZEICHENIMNAMEN1", "Donaudampfschifffahrtsgesellschaftskapitänsmützenradiosender1", "http://radio.example/breit", "0"),
    69: ("LETZTER", "Letzter Platz", "http://radio.example/ende", "0"),
}
if DEMO:
    with open(os.path.join(ROOT, "main", "settings.c"), encoding="utf-8") as source:
        rows = re.search(r"DEFAULT_STATIONS\[\] =\n(.*?);\n", source.read(), re.S).group(1)
    DEFAULTS = {slot: tuple(row.split(r"\t")) for slot, row in enumerate(re.findall(r'"(.*)\\n"', rows))}
stations = [DEFAULTS.get(slot, EMPTY) for slot in range(SLOTS)]
MAC = "00:00:5E:00:53:2A" if DEMO else "24:6F:28:12:34:56"  # the first one is from the range reserved for documentation
NETS = [
    {"ssid": "Heimnetz", "rssi": -48, "secure": True},
    {"ssid": "Heimnetz-Gast", "rssi": -52, "secure": False},
    {"ssid": "FRITZ!Box 7590 XY", "rssi": -66, "secure": True},
    {"ssid": "Werkstatt <Test> & Co", "rssi": -74, "secure": True},
    {"ssid": "Nachbar", "rssi": -88, "secure": True},
]


def ssid():
    """Name of the network the radio is in."""
    return text("Heimnetz", "HomeNet") if DEMO and state["ssid"] else state["ssid"]


def networks():
    """Networks found nearby."""
    if not DEMO:
        return NETS
    names = [(text("Heimnetz", "HomeNet"), -48, True), (text("Gastnetz", "GuestNet"), -52, False), (text("Werkstatt", "Workshop"), -71, True)]
    return [{"ssid": name, "rssi": rssi, "secure": secure} for name, rssi, secure in names]


def speakers():
    """Bluetooth devices found, the first one is the connected device."""
    if not DEMO:
        return [{"name": "JBL Flip 5", "rssi": -51}]
    return [{"name": text("Küche", "Kitchen"), "rssi": -51}, {"name": text("Kopfhörer", "Headphones"), "rssi": -63}]


def screenshot():
    """Sample picture in the format of the radio: BMP, 240x135, RGB565 through colour masks, bottom row first. Colour bars with a white border."""
    w, h = 240, 135
    colours = [0xF800, 0xFFE0, 0x07E0, 0x07FF, 0x001F, 0xF81F]
    rows = []
    for y in reversed(range(h)):
        edge = y in (0, h - 1)
        rows.append(struct.pack("<%dH" % w, *(0xFFFF if edge or x in (0, w - 1) else colours[x * len(colours) // w] for x in range(w))))
    data = b"".join(rows)
    head = struct.pack("<2sIII", b"BM", 66 + len(data), 0, 66)
    head += struct.pack("<IiiHHIIiiII", 40, w, h, 1, 16, 3, len(data), 2835, 2835, 0, 0)
    return head + struct.pack("<III", 0xF800, 0x07E0, 0x001F) + data


def text(de, en):
    return en if state["lang"] == "en" else de


def check_station(fields):
    """Checks short name, name, address and favourite of a slot. Returns the reason for the rejection, otherwise an empty string."""
    if fields[3] not in ("0", "1"):
        return text("Ungültige Angabe zum Favoriten", "Invalid favourite setting")
    if tuple(fields) == EMPTY:
        return ""
    if not all(fields[:3]):
        return text("Kurzname, Name und Adresse werden gebraucht", "Short name, name and address are required")
    if any(len(field.encode("utf-8", "surrogateescape")) > limit for field, limit in zip(fields, LIMITS)):
        return text("Ein Text ist zu lang", "A text is too long")
    if any(re.search(r"[\x00-\x1f\x7f\udc80-\udcff]", field) for field in fields):
        return text("Ein Text enthält ungültige Zeichen", "A text contains invalid characters")
    if not re.fullmatch(r"https?://\S+", fields[2]):
        return text("Die Adresse muss mit http:// oder https:// beginnen", "The address must start with http:// or https://")
    return ""


def number(line, limit):
    """Value of a line that consists only of a number from 0 to limit, otherwise None."""
    return int(line) if re.fullmatch(r"[0-9]{1,10}", line) and int(line) <= limit else None


def change_stations(path, body):
    """Carries out a change of the station list. Returns the response text and the status. The revision is checked before the content, nothing changes until all checks have passed. A list without stations turns into the default list."""
    bad = text("Unvollständige Angaben", "Incomplete data")
    lines = body.removesuffix("\n").split("\n")
    revision, lines = number(lines[0], 0xFFFFFFFF), lines[1:]
    if revision is None:
        return bad, 400
    current = revision == state["rev"]
    stale = text("Die Senderliste wurde inzwischen geändert", "The station list has changed in the meantime")
    new, station = list(stations), state["station"]
    if path == "/api/station":
        slot = number(lines[0], SLOTS - 1) if lines else None
        if slot is None:
            return bad, 400
        if not current:
            return stale, 409
        if len(lines) != 5:
            return bad, 400
        reason = check_station(lines[1:])
        if reason:
            return reason, 400
        new[slot] = tuple(lines[1:])
    elif path == "/api/stations/order":
        slots = [number(line, SLOTS - 1) for line in lines]
        if len(slots) != SLOTS or None in slots:
            return bad, 400
        if not current:
            return stale, 409
        if sorted(slots) != list(range(SLOTS)):
            return bad, 400
        new = [stations[slot] for slot in slots]
        station = slots.index(station)
    else:
        if not current:
            return stale, 409
        if len(lines) != SLOTS:
            return bad, 400
        new = [tuple(line.split("\t")) for line in lines]
        for slot, fields in enumerate(new):
            reason = check_station(fields) if len(fields) == 4 else bad
            if reason:
                return text("Platz", "Slot") + f" {slot + 1}: {reason}", 400
    if state["fail"]:
        state["fail"] -= 1
        return text("Speichern fehlgeschlagen", "Saving failed"), 500
    if not any(fields[2] for fields in new):
        new = [DEFAULTS.get(slot, EMPTY) for slot in range(SLOTS)]
    stations[:] = new
    state["station"] = station
    state["rev"] += 1
    return str(state["rev"]), 200


def step_station(direction):
    """Next used slot in the given direction, only favourites if that setting is on."""
    for distance in range(1, SLOTS):
        slot = (state["station"] + direction * distance) % SLOTS
        if stations[slot][2] and (stations[slot][3] == "1" or not state["fav"]):
            state["station"] = slot
            return


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def send(self, body, ctype="application/json", code=200):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = urlparse(self.path).path
        if path == "/":
            self.send(open(os.path.join(ROOT, "main", "www", "index.html"), "rb").read(), "text/html; charset=utf-8")
        elif path == "/api/status":
            self.send(json.dumps({
                "ver": VERSION, "lang": state["lang"], "heap": 61000, "minheap": 55000, "uptime": int(time.time() - START),
                "vol": state["vol"], "volmax": 20, "station": state["station"], "count": sum(1 for s in stations if s[2]),
                "rev": state["rev"], "fav": state["fav"],
                "play": state["play"], "sink": False, "bright": state["bright"],
                "wifi": {"ssid": ssid(), "ip": "" if AP else "192.168.1.57", "mac": MAC,
                         "rssi": 0 if AP else -58, "ap": AP, "try": state["try"]},
                "bt": {"state": 4 if not AP else 0, "name": "" if AP else speakers()[0]["name"]},
                "radio": {"state": 0 if AP else 3, "name": stations[state["station"]][1],
                          "title": "" if AP else "Giant Rooks - Slow Dance", "err": "", "bitrate": 128,
                          "rate": 48000, "buf": 80, "rebuf": 0, "gaps": 0}}))
        elif path == "/api/stations":
            self.send("\n".join([str(state["rev"])] + ["\t".join(s) for s in stations]) + "\n", "text/plain; charset=utf-8")
        elif path == "/api/wifiscan":
            time.sleep(1.5)
            self.send(json.dumps(networks()))
        elif path == "/api/screenshot":
            time.sleep(1.5)
            self.send(screenshot(), "image/bmp")
        elif path == "/api/bt":
            self.send(json.dumps({"scanning": False, "devices": speakers()}))
        else:
            self.send("nicht gefunden", "text/plain", 404)

    def do_POST(self):
        url = urlparse(self.path)
        q = parse_qs(url.query)
        # Invalid bytes become the characters U+DC80 to U+DCFF, check_station() rejects them
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode("utf-8", "surrogateescape")
        if url.path == "/api/cmd":
            c, v = q.get("c", [""])[0], q.get("v", [""])[0]
            if c == "lang":
                state["lang"] = "en" if v.startswith("e") else "de"
            elif c == "vol":
                state["vol"] = int(v)
            elif c == "bright":
                if not v.isdigit() or not 5 <= int(v) <= 100:
                    self.send("Unbekanntes Kommando", "text/plain", 400)
                    return
                state["bright"] = int(v)
            elif c == "toggle":
                state["play"] = not state["play"]
            elif c == "play" and v:
                if v.isdigit() and int(v) < SLOTS and stations[int(v)][2]:
                    state["station"], state["play"] = int(v), True
            elif c in ("next", "prev"):
                step_station(1 if c == "next" else -1)
            elif c == "fav":
                state["fav"] = v == "1"
            self.send("ok", "text/plain")
        elif url.path in ("/api/station", "/api/stations", "/api/stations/order"):
            answer, code = change_stations(url.path, body)
            self.send(answer, "text/plain; charset=utf-8", code)
        elif url.path == "/mock":
            state["fail"] = int(q.get("fail", ["0"])[0])
            self.send("ok", "text/plain")
        elif url.path == "/api/wifi":
            state["ssid"] = body.split("\n")[0]
            state["try"] = 1
            self.send("ok", "text/plain")
        else:
            self.send("nicht gefunden", "text/plain", 404)


HTTPServer(("127.0.0.1", PORT), Handler).serve_forever()

#!/usr/bin/env python3
"""Puts the web flasher together with the finished firmware and serves it for tests on this computer.

  tools/webflasher/webflasher.py build             check the build, write the page to out/site and the files for the release to out/release
  tools/webflasher/webflasher.py serve             serve out/site at http://localhost:8642, with the simulation at /_sim/
  tools/webflasher/webflasher.py compare ADDRESS   download every file of out/site from ADDRESS and compare it

build uses the result of tools/idf.sh build and stops at the first finding, before anything is written. The addresses come from build/flasher_args.json, the version from main/board.h. The page writes the same bytes that are in the files for the release.

The content of out/site belongs on the branch gh-pages. The browser offers serial ports only over https or on localhost.

The simulation is the same page with a simulated board instead of the serial port, see sim/mock.js.
"""
import argparse
import hashlib
import json
import posixpath
import re
import shutil
import struct
import sys
import urllib.error
import urllib.parse
import urllib.request
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PAGE = ROOT / "webflasher"
SIM = HERE / "sim"
OUT = HERE / "out"
MANIFEST = "firmware/manifest.json"
MANIFEST_FORMAT = 1  # must match MANIFEST_FORMAT in webflasher/core.js
SOURCE = "https://github.com/DIYLAB-DE/TTGO-Radio/tree/"
BUNDLE_SHA256 = "d6a4b0b7c9b747a7370cfa976164a962f56332d5faa7c3b45cdb95a2a8b1d456"  # origin in webflasher/esptool-js/README.md
PORT = 8642

SECTOR = 0x1000
FLASH_SIZE = 16 * 1024 * 1024
IMAGE_MAGIC = 0xE9
IMAGE_HEADER = 24
CHIP_ID = 0  # ESP32 in the header of an image
FLASH_MODES = {"qio": 0, "qout": 1, "dio": 2, "dout": 3}
FLASH_SIZES = {"4MB": 2, "8MB": 3, "16MB": 4}
FLASH_FREQS = {"40m": 0, "26m": 1, "20m": 2, "80m": 15}
APP_DESC = 0x20  # address of the description that ESP-IDF puts into every program
APP_DESC_MAGIC = 0xABCD5432
ENTRY_SIZE = 32
ENTRY_MAGIC = 0x50AA
CHECKSUM_MAGIC = 0xEBEB  # last entry of the partition table, with the MD5 of the entries before it
TYPE_APP = 0
ERASE = ("nvs", "stations")  # partitions that a first installation empties


class BuildError(Exception):
    """Finding that stops the build. The text is shown to the developer."""


def require(condition, text):
    if not condition:
        raise BuildError(text)


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def md5(data):
    return hashlib.md5(data).hexdigest()


def check_image(name, data, settings):
    """Checks header, flash settings and the appended SHA-256 of a program or bootloader image."""
    require(len(data) > IMAGE_HEADER and data[0] == IMAGE_MAGIC, f"{name} ist kein ESP-Abbild.")
    require(struct.unpack_from("<H", data, 12)[0] == CHIP_ID, f"{name} ist nicht für den ESP32 gebaut.")
    flash = (FLASH_MODES[settings["flash_mode"]], FLASH_SIZES[settings["flash_size"]] << 4 | FLASH_FREQS[settings["flash_freq"]])
    # idf.py flash passes these values to esptool, the page writes the header as it is
    require((data[2], data[3]) == flash, f"{name}: Der Kopf nennt andere Flash-Einstellungen als build/flasher_args.json.")
    pos = IMAGE_HEADER
    for _ in range(data[1]):
        require(pos + 8 <= len(data), f"{name} ist unvollständig.")
        pos += 8 + struct.unpack_from("<I", data, pos + 4)[0]
    end = (pos + 16) // 16 * 16
    require(data[23] == 1 and len(data) == end + 32 and hashlib.sha256(data[:end]).digest() == data[end:], f"{name}: Die angehängte SHA-256 stimmt nicht.")


def read_table(data):
    """Returns the entries of a binary partition table as {name: (type, address, size)}."""
    entries = {}
    for pos in range(0, len(data) - ENTRY_SIZE + 1, ENTRY_SIZE):
        magic, kind, _, address, size, label = struct.unpack_from("<HBBII16s", data, pos)
        if magic == CHECKSUM_MAGIC:
            require(entries and data[pos + 16:pos + ENTRY_SIZE] == hashlib.md5(data[:pos]).digest(), "Partitionstabelle: Die Prüfsumme stimmt nicht.")
            return entries
        require(magic == ENTRY_MAGIC, "Partitionstabelle: Ein Eintrag trägt keine Kennung.")
        entries[label.rstrip(b"\0").decode("ascii")] = (kind, address, size)
    raise BuildError("Partitionstabelle: Der letzte Eintrag mit der Prüfsumme fehlt.")


def read_csv(text):
    """Returns the partitions of partitions.csv as {name: (address, size)}."""
    rows = [[field.strip() for field in line.split("#")[0].split(",")] for line in text.splitlines()]
    return {row[0]: (int(row[3], 0), int(row[4], 0)) for row in rows if len(row) >= 5}


def read_build(root, build):
    """Checks the files of a build. Returns the version, the description of the program and the parts as (name, address, data) in the order bootloader, partition table, program, and the areas to empty as (name, address, size)."""
    found = re.search(r'^#define APP_VERSION\s+"([^"]+)"', (root / "main" / "board.h").read_text(encoding="utf-8"), re.M)
    require(found, "APP_VERSION fehlt in main/board.h.")
    version = found.group(1)
    try:
        args = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))
        boot, table, app = ((int(args[key]["offset"], 0), (build / args[key]["file"]).read_bytes()) for key in ("bootloader", "partition-table", "app"))
    except FileNotFoundError as error:
        raise BuildError(f"{error.filename} fehlt, zuerst tools/idf.sh build ausführen.") from None
    require(args["extra_esptool_args"]["chip"] == "esp32", "Der Build ist nicht für den ESP32.")
    settings = args["flash_settings"]
    require(settings["flash_size"] == "16MB", "Der Build ist nicht für 16 MB Flash.")
    check_image("Bootloader", boot[1], settings)
    check_image("Programm", app[1], settings)

    partitions = read_table(table[1])
    require({name: entry[1:] for name, entry in partitions.items()} == read_csv((root / "partitions.csv").read_text(encoding="utf-8")), "Die Partitionstabelle im Build entspricht nicht partitions.csv.")
    require(all(address >= table[0] + SECTOR and address + size <= FLASH_SIZE for _, address, size in partitions.values()), "Eine Partition liegt außerhalb des nutzbaren Flashs.")
    apps = [entry[1:] for entry in partitions.values() if entry[0] == TYPE_APP]
    require(len(apps) == 1 and apps[0][0] == app[0] and len(app[1]) <= apps[0][1], "Das Programm passt nicht in seine Partition.")
    require(boot[0] + len(boot[1]) <= table[0], "Der Bootloader reicht in die Partitionstabelle.")
    require(len(table[1]) <= SECTOR, "Die Partitionstabelle ist größer als ein Sektor.")
    require(all(name in partitions and partitions[name][0] != TYPE_APP for name in ERASE), f"Die Partitionen {' und '.join(ERASE)} fehlen.")

    magic, idf_state, project = struct.unpack_from("<I12x32s32s", app[1], APP_DESC)
    require(magic == APP_DESC_MAGIC and project.rstrip(b"\0") == b"ttgo_radio", "Das Programm ist nicht TTGO-Radio.")
    require(f"TTGO-Radio {version}\0".encode() in app[1], f"Das Programm enthält die Version {version} nicht, der Build ist veraltet.")
    parts = [("bootloader.bin", *boot), ("partitions.bin", *table), ("ttgo-radio.bin", *app)]
    # esptool-js pads to multiples of 4, the checksums of the manifest would then no longer describe the flash
    require(all(address % SECTOR == 0 and len(data) % 4 == 0 for _, address, data in parts), "Eine Datei hat eine unpassende Adresse oder Größe.")
    return version, idf_state.rstrip(b"\0").decode(), parts, [(name, *partitions[name][1:]) for name in ERASE]


def full_image(parts):
    """Returns one image from address 0 to the end of the program. Gaps are filled like erased flash, the partition stations lies behind the end and is not included."""
    image = bytearray(b"\xff" * max(address + len(data) for _, address, data in parts))
    for _, address, data in parts:
        image[address:address + len(data)] = data
    return bytes(image)


def build(root=ROOT, build_dir=None, out=OUT):
    """Writes site and release to out and returns the manifest."""
    version, idf_state, parts, erase = read_build(root, build_dir or root / "build")
    require(sha256((PAGE / "esptool-js" / "bundle.js").read_bytes()) == BUNDLE_SHA256, "webflasher/esptool-js/bundle.js ist nicht die festgelegte Fassung.")
    manifest = {
        "format": MANIFEST_FORMAT,
        "chip": "ESP32",
        "flashSize": FLASH_SIZE,
        "version": version,
        "source": SOURCE + version,
        "files": [{"name": name, "path": f"{version}/{name}", "address": address, "size": len(data), "sha256": sha256(data), "md5": md5(data)} for name, address, data in parts],
        # Emptied by writing 0xFF, the page compares the MD5 of the area afterwards
        "erase": [{"name": name, "address": address, "size": size, "md5": md5(b"\xff" * size)} for name, address, size in erase],
    }
    site, release = out / "site", out / "release"
    for folder in (site, release):
        shutil.rmtree(folder, ignore_errors=True)
    shutil.copytree(PAGE, site)
    (site / "firmware" / version).mkdir(parents=True)
    for name, _, data in parts:
        (site / "firmware" / version / name).write_bytes(data)
    (site / MANIFEST).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    # GitHub Pages then serves the folder as it is
    (site / ".nojekyll").touch()
    release.mkdir()
    for kind, data in (("full", full_image(parts)), ("update", parts[2][2])):
        (release / f"TTGO-Radio-{version}-{kind}.bin").write_bytes(data)

    print(f"Web-Flasher {version}, Stand laut Programm: {idf_state}")
    for entry in manifest["files"]:
        print(f"  {entry['address']:#08x} {entry['size']:9d}  {entry['sha256']}  {entry['name']}")
    for entry in manifest["erase"]:
        print(f"  {entry['address']:#08x} {entry['size']:9d}  wird bei der ersten Installation geleert: {entry['name']}")
    for path in sorted(release.iterdir()):
        print(f"  {path.stat().st_size:18d}  {sha256(path.read_bytes())}  {path.name}")
    print(f"Seite: {site}\nDateien für das Release: {release}")
    if idf_state.endswith("-dirty"):
        print("NICHT VERÖFFENTLICHEN: Der Build enthält Änderungen, die nicht im Git sind.")
    return manifest


def compare(address, site=OUT / "site"):
    """Compares every file of site with the one at address. Returns the number of files that differ or are missing."""
    require((site / MANIFEST).is_file(), "Zuerst build ausführen.")
    bad = 0
    for path in sorted(p for p in site.rglob("*") if p.is_file() and not p.name.startswith(".")):
        name = path.relative_to(site).as_posix()
        try:
            with urllib.request.urlopen(f"{address.rstrip('/')}/{urllib.parse.quote(name)}", timeout=60) as answer:
                result = "gleich" if answer.read() == path.read_bytes() else "ABWEICHEND"
        except urllib.error.HTTPError as error:
            error.close()
            result = f"FEHLT (HTTP {error.code})"
        except OSError as error:
            result = f"FEHLT ({error})"
        bad += result != "gleich"
        print(f"  {result:10}  {name}")
    print("Alle Dateien sind bytegleich." if bad == 0 else f"{bad} Dateien weichen ab oder fehlen.")
    return bad


class Handler(SimpleHTTPRequestHandler):
    """Serves server.site, and below /_sim/ the same page with the files from sim/ in front."""

    def translate_path(self, path):
        parts = [p for p in posixpath.normpath(urllib.parse.unquote(urllib.parse.urlsplit(path).path)).split("/") if p not in ("", ".", "..")]
        if parts[:1] == ["_sim"]:
            parts = parts[1:]
            if parts and SIM.joinpath(*parts).is_file():
                return str(SIM.joinpath(*parts))
        return str(self.server.site.joinpath(*parts))

    def do_POST(self):
        """Takes the result of the test cases, see sim/cases.js."""
        self.server.result = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        self.send_response(204)
        self.end_headers()

    def end_headers(self):
        # A changed page or a new manifest then applies at once
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, *args):
        pass


def make_server(port, site=OUT / "site"):
    require((site / MANIFEST).is_file(), "Zuerst build ausführen.")
    server = ThreadingHTTPServer(("127.0.0.1", port), Handler)
    server.site, server.result = site, None
    return server


def main():
    parser = argparse.ArgumentParser(description="Web-Flasher zusammenstellen, ausliefern und vergleichen.")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("build", help="Seite und Dateien für das Release aus dem fertigen Build erzeugen")
    commands.add_parser("serve", help="Seite auf diesem Rechner ausliefern").add_argument("--port", type=int, default=PORT)
    commands.add_parser("compare", help="eine veröffentlichte Seite mit out/site vergleichen").add_argument("address")
    args = parser.parse_args()
    try:
        if args.command == "build":
            build()
        elif args.command == "compare":
            sys.exit(1 if compare(args.address) else 0)
        else:
            server = make_server(args.port)
            print(f"Web-Flasher: http://localhost:{args.port}/  Simulation: http://localhost:{args.port}/_sim/  Testfälle: http://localhost:{args.port}/_sim/cases.html", flush=True)
            server.serve_forever()
    except BuildError as error:
        sys.exit(str(error))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()

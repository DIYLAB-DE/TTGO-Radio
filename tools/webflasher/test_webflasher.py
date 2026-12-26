#!/usr/bin/env python3
"""Tests of the web flasher without a board: the checks of webflasher.py against a small artificial build, then the page with the simulated board in Chrome and Firefox. A browser that is not installed is skipped.

  tools/webflasher/test_webflasher.py
"""
import contextlib
import hashlib
import io
import json
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import webflasher  # noqa: E402

VERSION = "v99.1.2"
CSV = "# Name, Type, SubType, Offset, Size\nnvs, data, nvs, 0x9000, 0x17000\nfactory, app, factory, 0x20000, 0xFD0000\nstations, data, 0x80, 0xFF0000, 0x10000\n"
LAYOUT = [("nvs", 1, 2, 0x9000, 0x17000), ("factory", 0, 0, 0x20000, 0xFD0000), ("stations", 1, 0x80, 0xFF0000, 0x10000)]
BROWSER_LIMIT = 240  # seconds for all cases in one browser


def image(content=b"", size=0x400, chip=0, flash=b"\x02\x40"):
    """Image with one segment and a valid appended SHA-256."""
    body = content + b"\0" * (size - len(content))
    data = bytes([0xE9, 1]) + flash + b"\0" * 8 + struct.pack("<H", chip) + b"\0" * 9 + b"\x01" + struct.pack("<II", 0x3F400020, len(body)) + body
    data += b"\0" * ((len(data) + 16) // 16 * 16 - len(data))
    return data + hashlib.sha256(data).digest()


def program(version=VERSION, project=b"ttgo_radio", size=0x9000, **options):
    description = struct.pack("<I12x32s32s", webflasher.APP_DESC_MAGIC, b"abc1234", project)
    return image(description + f"TTGO-Radio {version}\0".encode(), size, **options)


def table(layout=LAYOUT, checksum=True):
    entries = b"".join(struct.pack("<HBBII16sI", 0x50AA, kind, sub, address, size, name.encode(), 0) for name, kind, sub, address, size in layout)
    data = entries + (b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(entries).digest() if checksum else b"")
    return data + b"\xff" * (3072 - len(data))


class TestCase(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.out = self.root / "out"

    def build(self, csv=CSV, size="16MB", **files):
        """Builds from an artificial project. files replaces boot, table or app, None leaves the file out."""
        parts = {"boot": image(), "table": table(), "app": program()} | files
        shutil.rmtree(self.root / "build", ignore_errors=True)
        (self.root / "build").mkdir()
        (self.root / "main").mkdir(exist_ok=True)
        (self.root / "main" / "board.h").write_text(f'#define APP_VERSION "{VERSION}"  ///< version\n', encoding="utf-8")
        (self.root / "partitions.csv").write_text(csv, encoding="utf-8")
        for name, data in parts.items():
            if data is not None:
                (self.root / "build" / name).write_bytes(data)
        args = {"flash_settings": {"flash_mode": "dio", "flash_size": size, "flash_freq": "40m"}, "extra_esptool_args": {"chip": "esp32"}}
        args |= {key: {"offset": offset, "file": name} for key, offset, name in (("bootloader", "0x1000", "boot"), ("partition-table", "0x8000", "table"), ("app", "0x20000", "app"))}
        (self.root / "build" / "flasher_args.json").write_text(json.dumps(args), encoding="utf-8")
        with contextlib.redirect_stdout(io.StringIO()):
            return webflasher.build(self.root, out=self.out)


class BuildTest(TestCase):
    def test_site_and_release_hold_the_same_bytes(self):
        manifest = self.build()
        site = self.out / "site"
        self.assertEqual(json.loads((site / webflasher.MANIFEST).read_text(encoding="utf-8")), manifest)
        self.assertEqual((manifest["chip"], manifest["flashSize"], manifest["version"]), ("ESP32", 0x1000000, VERSION))
        self.assertEqual([(f["name"], f["address"]) for f in manifest["files"]], [("bootloader.bin", 0x1000), ("partitions.bin", 0x8000), ("ttgo-radio.bin", 0x20000)])
        self.assertEqual([(e["name"], e["address"], e["size"]) for e in manifest["erase"]], [("nvs", 0x9000, 0x17000), ("stations", 0xFF0000, 0x10000)])
        full = (self.out / "release" / f"TTGO-Radio-{VERSION}-full.bin").read_bytes()
        rest = bytearray(full)
        for entry in manifest["files"]:
            data = (site / "firmware" / entry["path"]).read_bytes()
            self.assertEqual((len(data), hashlib.sha256(data).hexdigest(), hashlib.md5(data).hexdigest()), (entry["size"], entry["sha256"], entry["md5"]))
            self.assertEqual(full[entry["address"]:entry["address"] + len(data)], data)
            rest[entry["address"]:entry["address"] + len(data)] = b"\xff" * len(data)
        self.assertEqual(rest, b"\xff" * len(rest), "gaps are not empty")
        self.assertEqual((self.out / "release" / f"TTGO-Radio-{VERSION}-update.bin").read_bytes(), data)
        for entry in manifest["erase"]:
            self.assertEqual(entry["md5"], hashlib.md5(b"\xff" * entry["size"]).hexdigest())
        for path in webflasher.PAGE.rglob("*"):
            if path.is_file():
                self.assertEqual((site / path.relative_to(webflasher.PAGE)).read_bytes(), path.read_bytes(), path.name)
        self.assertTrue((site / ".nojekyll").is_file())

    def test_findings_stop_before_anything_is_written(self):
        broken = bytearray(program())
        broken[0x100] ^= 1
        bad_table = bytearray(table())
        bad_table[4] ^= 1
        moved = [LAYOUT[0], ("factory", 0, 0, 0x30000, 0xFC0000), LAYOUT[2]]
        moved_csv = CSV.replace("0x20000, 0xFD0000", "0x30000, 0xFC0000")
        cases = {
            "zuerst tools/idf.sh build": {"app": None},
            "nicht für 16 MB": {"size": "4MB"},
            "Bootloader ist kein ESP-Abbild": {"boot": b"\xaa" * 0x400},
            "Programm ist nicht für den ESP32": {"app": program(chip=9)},
            "Der Kopf nennt andere Flash-Einstellungen": {"boot": image(flash=b"\x02\x20")},
            "Programm: Die angehängte SHA-256": {"app": bytes(broken)},
            "Programm ist unvollständig": {"app": program()[:30]},
            "Die Prüfsumme stimmt nicht": {"table": bytes(bad_table)},
            "Ein Eintrag trägt keine Kennung": {"table": table(checksum=False)},
            "entspricht nicht partitions.csv": {"table": table(moved)},
            "passt nicht in seine Partition": {"table": table(moved), "csv": moved_csv},
            "Der Bootloader reicht in": {"boot": image(size=0x7000)},
            "nvs und stations fehlen": {"table": table(LAYOUT[:2]), "csv": CSV[:CSV.index("stations")]},
            "ist nicht TTGO-Radio": {"app": program(project=b"hello_world")},
            f"enthält die Version {VERSION} nicht": {"app": program(version=VERSION + ".1")},
        }
        for text, files in cases.items():
            with self.subTest(text):
                with self.assertRaisesRegex(webflasher.BuildError, text):
                    self.build(**files)
                self.assertFalse(self.out.exists())

    def test_compare(self):
        self.build()
        site = self.out / "site"
        server = self.serve(site)
        copy = self.root / "copy"
        shutil.copytree(site, copy)
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            self.assertEqual(webflasher.compare(server, copy), 0)
            (copy / "core.js").write_text("changed", encoding="utf-8")
            (copy / "new.txt").write_text("missing on the server", encoding="utf-8")
            self.assertEqual(webflasher.compare(server + "/", copy), 2)
        self.assertRegex(output.getvalue(), r"ABWEICHEND\s+core\.js")
        self.assertRegex(output.getvalue(), r"FEHLT .*new\.txt")

    def serve(self, site):
        self.server = webflasher.make_server(0, site)
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        return f"http://localhost:{self.server.server_address[1]}"


class PageTest(BuildTest):
    """The page with the simulated board. Inherits build and serve, the tests of BuildTest are switched off."""
    test_site_and_release_hold_the_same_bytes = test_findings_stop_before_anything_is_written = test_compare = None

    def run_cases(self, command):
        if shutil.which(command[0]) is None:
            self.skipTest(f"{command[0]} ist nicht installiert")
        self.build()
        address = self.serve(self.out / "site")
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
            browser = subprocess.Popen([part.replace("PROFILE", profile) for part in command] + [f"{address}/_sim/cases.html"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            try:
                end = time.time() + BROWSER_LIMIT
                while self.server.result is None and time.time() < end:
                    time.sleep(0.2)
            finally:
                browser.terminate()
                browser.wait()
        self.assertIsNotNone(self.server.result, "Der Browser hat kein Ergebnis geschickt.")
        failed = [f"{case['name']}: {case['error']}" for case in self.server.result if case["error"]]
        print(f"\n{command[0]}: {len(self.server.result)} Fälle, {len(failed)} Fehler", file=sys.stderr)
        self.assertEqual(failed, [], "\n" + "\n".join(failed))
        self.assertGreater(len(self.server.result), 40)

    def test_chrome(self):
        self.run_cases(["google-chrome", "--headless=new", "--no-first-run", "--user-data-dir=PROFILE"])

    def test_firefox(self):
        self.run_cases(["firefox", "--headless", "--no-remote", "--profile", "PROFILE"])


if __name__ == "__main__":
    unittest.main()

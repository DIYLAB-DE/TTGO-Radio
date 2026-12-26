/** Interface and sequence of the web flasher: read the manifest, check the board, load and check the files, write, compare, restart. */

import { FlasherError, PROGRAM, TABLE, checkManifest, megabytes, sha256Hex, totalProgress } from "./core.js";
import { TEXTS, text } from "./texts.js";

const MANIFEST = "firmware/manifest.json";
const LANGUAGE_KEY = "ttgo-radio.language";
const LOG_MAX = 100000; // characters, older lines are dropped
const VIEWS = ["start", "busy", "found", "done", "failed"];

/**
 * Connects the page with the access to the board and shows the start view.
 * @param {{browserHint: () => string | null, connectDevice: (options: {log: (text: string) => void}) => Promise<object>}} access the functions from device.js, in the simulation a mock with the same return values
 */
export async function start({ browserHint, connectDevice }) {
  const el = (id) => document.getElementById(id);
  const manifestUrl = new URL(MANIFEST, document.baseURI);
  const hint = browserHint();
  let language = chooseLanguage();
  let manifest = null;
  let device = null;
  let update = false; // true: the board carries the partition table of this firmware, stored data is kept
  let busy = false;

  // ===================================================================
  // Texts and views
  // ===================================================================

  function chooseLanguage() {
    let stored = null;
    try {
      stored = localStorage.getItem(LANGUAGE_KEY);
    } catch {
      // Without access to the storage the language of the browser applies
    }
    if (stored in TEXTS) return stored;
    return navigator.language.toLowerCase().startsWith("de") ? "de" : "en";
  }

  /** Remembers key and values at the element, so that a change of language also translates messages that are already shown. */
  function setText(element, key, values = {}) {
    element.dataset.i18n = key;
    element.dataset.values = JSON.stringify(values);
    element.textContent = text(language, key, values);
  }

  function translate() {
    document.documentElement.lang = language;
    document.title = text(language, "page.title");
    el("language").value = language;
    for (const element of document.querySelectorAll("[data-i18n]")) {
      element.textContent = text(language, element.dataset.i18n, JSON.parse(element.dataset.values || "{}"));
    }
    for (const element of document.querySelectorAll("[data-href]")) {
      element.href = text(language, element.dataset.href);
    }
  }

  function show(view) {
    for (const name of VIEWS) el(name).hidden = name !== view;
  }

  /** Shows what is going on. keep shows the request to leave cable and page alone. */
  function showBusy(key, keep = false) {
    el("progress").removeAttribute("value");
    el("keep").hidden = !keep;
    setText(el("status"), key);
    show("busy");
  }

  function log(line) {
    const box = el("log");
    box.textContent = (box.textContent + line).slice(-LOG_MAX);
    box.scrollTop = box.scrollHeight;
  }

  /** Shows an error. written tells whether writing had already begun. */
  function showError(error, written = false) {
    let shown = error;
    if (!(error instanceof FlasherError)) {
      log(`${error?.stack || error}\n`);
      shown = new FlasherError(written ? "error.write" : "error.unknown");
    }
    log(`Stopped: ${shown.key}\n`);
    setText(el("errorText"), shown.key, shown.values);
    el("errorNote").hidden = written && !update;
    setText(el("errorNote"), written ? "error.kept" : "error.unchanged");
    show("failed");
  }

  // ===================================================================
  // Files
  // ===================================================================

  async function loadManifest() {
    try {
      const answer = await fetch(manifestUrl, { cache: "no-store" });
      if (!answer.ok) throw new Error(`HTTP ${answer.status}`);
      manifest = checkManifest(await answer.json());
    } catch (error) {
      log(`Manifest: ${error}\n`);
      el("firmware").classList.add("error");
      setText(el("firmware"), "error.manifest");
      return;
    }
    setText(el("firmware"), "start.firmware", { version: manifest.version });
    el("source").href = manifest.source;
    el("connect").disabled = hint !== null;
  }

  /** Loads a file and compares size and SHA-256 with the manifest. */
  async function loadFile(file) {
    let data;
    try {
      const answer = await fetch(new URL(file.path, manifestUrl));
      if (!answer.ok) throw new Error(`HTTP ${answer.status}`);
      data = new Uint8Array(await answer.arrayBuffer());
    } catch (error) {
      log(`${file.path}: ${error}\n`);
      throw new FlasherError("error.download");
    }
    if (data.length !== file.size || (await sha256Hex(data)) !== file.sha256) throw new FlasherError("error.damaged");
    log(`${file.path}: ${data.length} bytes, SHA-256 matches\n`);
    return { ...file, data, status: "busy.write" };
  }

  // ===================================================================
  // Board
  // ===================================================================

  /** Releases the port. A restart only makes sense while the program on the board is complete. */
  async function release(restart) {
    const old = device;
    device = null;
    if (old === null) return;
    if (restart) await old.restart();
    await old.close();
  }

  /** Whether the board carries the partition table of this firmware. A different result is read twice, because a transmission error would turn an update into a first installation. */
  async function hasTable() {
    const table = manifest.files.find((file) => file.name === TABLE);
    const first = await device.md5(table.address, table.size);
    if (first === table.md5) return true;
    if ((await device.md5(table.address, table.size)) !== first) throw new FlasherError("error.noAnswer");
    return false;
  }

  async function connect() {
    showBusy("busy.connect");
    try {
      device = await connectDevice({ log });
      if (device.chip !== manifest.chip) throw new FlasherError("error.chip", { chip: device.chip });
      if (device.flashSize === null) throw new FlasherError("error.flashUnknown");
      if (device.flashSize < manifest.flashSize) throw new FlasherError("error.flashSmall", { mb: megabytes(device.flashSize), needed: megabytes(manifest.flashSize) });
      update = await hasTable();
    } catch (error) {
      await release(true);
      showError(error);
      return;
    }
    log(update ? "Partition table of TTGO-Radio found: update\n" : "Other or no partition table: first installation\n");
    setText(el("board"), "found.boardValue", { chip: device.chip, mb: megabytes(device.flashSize) });
    el("mac").textContent = device.mac;
    el("version").textContent = manifest.version;
    setText(el("plan"), update ? "found.update" : "found.first");
    setText(el("planText"), update ? "found.updateText" : "found.firstText");
    el("planBox").classList.toggle("warn", !update);
    el("confirmBox").hidden = update;
    el("confirm").checked = false;
    setText(el("install"), update ? "button.update" : "button.first");
    el("install").disabled = !update;
    show("found");
  }

  /**
   * Writes the firmware. An update replaces only the program. A first installation empties the areas for stored data and writes everything.
   * The partition table comes last: until everything before it is written and checked, the board does not count as installed, and a new attempt is a complete first installation again.
   */
  async function install() {
    let written = false;
    busy = true;
    showBusy("busy.load", true);
    try {
      const wanted = manifest.files.filter((file) => !update || file.name === PROGRAM);
      const files = [];
      for (const file of wanted) files.push(await loadFile(file));
      const empty = update ? [] : manifest.erase.map((area) => ({ ...area, data: new Uint8Array(area.size).fill(0xff), status: "busy.erase" }));
      const parts = [...empty, ...files.filter((file) => file.name !== TABLE), ...files.filter((file) => file.name === TABLE)];
      const sizes = parts.map((part) => part.size);
      written = true;
      for (const [index, part] of parts.entries()) {
        setText(el("status"), part.status);
        await device.write([part], (_, share) => {
          el("progress").value = totalProgress(sizes, index, share);
        });
        setText(el("status"), "busy.verify");
        const sum = await device.md5(part.address, part.size);
        log(`${part.name}: MD5 in the flash ${sum}, expected ${part.md5}\n`);
        if (sum !== part.md5) throw new FlasherError("error.verify");
      }
      showBusy("busy.restart");
      await release(true);
      setText(el("doneText"), update ? "done.update" : "done.first", { version: manifest.version });
      el("next").hidden = update;
      show("done");
    } catch (error) {
      await release(!written);
      showError(error, written);
    } finally {
      busy = false;
    }
  }

  async function cancel() {
    showBusy("busy.restart");
    await release(true);
    show("start");
  }

  // ===================================================================
  // Start
  // ===================================================================

  el("language").addEventListener("change", () => {
    language = el("language").value;
    try {
      localStorage.setItem(LANGUAGE_KEY, language);
    } catch {
      // Without access to the storage the choice applies until the page is closed
    }
    translate();
  });
  el("connect").addEventListener("click", connect);
  el("retry").addEventListener("click", connect);
  el("confirm").addEventListener("change", () => {
    el("install").disabled = !el("confirm").checked;
  });
  el("install").addEventListener("click", install);
  el("cancel").addEventListener("click", cancel);
  el("another").addEventListener("click", () => show("start"));
  // The browser asks before the page is closed while the board is being written
  window.addEventListener("beforeunload", (event) => {
    if (busy) event.preventDefault();
  });

  if (hint !== null) setText(el("browser"), hint);
  el("browser").hidden = hint === null;
  translate();
  show("start");
  await loadManifest();
}

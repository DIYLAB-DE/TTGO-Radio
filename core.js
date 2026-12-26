/** Checks and small helpers of the web flasher that need neither a page nor a board. */

export const MANIFEST_FORMAT = 1; // must match MANIFEST_FORMAT in tools/webflasher/webflasher.py
export const BOOTLOADER = "bootloader.bin";
export const TABLE = "partitions.bin";
export const PROGRAM = "ttgo-radio.bin";
const SECTOR = 0x1000; // smallest area of the flash that can be erased

/** Error with the key of the text for the page. values fills the placeholders of the text. */
export class FlasherError extends Error {
  constructor(key, values = {}) {
    super(key);
    this.name = "FlasherError";
    this.key = key;
    this.values = values;
  }
}

/**
 * Decides from the features of the browser whether the page can work.
 * @param {{serial: boolean, mobile: boolean}} features whether the browser offers serial ports, whether it runs on a phone or tablet
 * @returns {string | null} key of the hint, null if nothing is in the way
 */
export function checkBrowser({ serial, mobile }) {
  if (mobile) return "browser.mobile";
  return serial ? null : "browser.missing";
}

/**
 * Checks the manifest that tools/webflasher/webflasher.py wrote and returns it.
 * @throws {FlasherError} error.manifest
 */
export function checkManifest(manifest) {
  const number = (value, min, step) => Number.isInteger(value) && value >= min && value % step === 0;
  const hex = (value, length) => typeof value === "string" && value.length === length && /^[0-9a-f]+$/.test(value);
  const area = (entry) => number(entry.address, 0, SECTOR) && number(entry.size, 4, 4) && entry.address + entry.size <= manifest.flashSize && hex(entry.md5, 32);
  const valid = manifest?.format === MANIFEST_FORMAT
    && typeof manifest.chip === "string" && /^v[\d.]+$/.test(manifest.version) && /^https:\/\//.test(manifest.source)
    && number(manifest.flashSize, SECTOR, SECTOR)
    && Array.isArray(manifest.files) && manifest.files.map((file) => file.name).join() === [BOOTLOADER, TABLE, PROGRAM].join()
    && manifest.files.every((file) => area(file) && hex(file.sha256, 64) && file.path === `${manifest.version}/${file.name}`)
    && Array.isArray(manifest.erase) && manifest.erase.length > 0 && manifest.erase.every((entry) => area(entry) && entry.size % SECTOR === 0);
  if (!valid) throw new FlasherError("error.manifest");
  return manifest;
}

/** SHA-256 in lower-case hexadecimal digits. The browser only offers this over https and on localhost. */
export async function sha256Hex(data) {
  const sum = new Uint8Array(await crypto.subtle.digest("SHA-256", data));
  return Array.from(sum, (byte) => byte.toString(16).padStart(2, "0")).join("");
}

/** Bytes in whole megabytes. */
export function megabytes(bytes) {
  return Math.round(bytes / (1024 * 1024));
}

/**
 * Progress over several parts between 0 and 1.
 * @param {number[]} sizes sizes of the parts in the order of writing
 * @param {number} index part that is being written
 * @param {number} share finished share of this part between 0 and 1
 */
export function totalProgress(sizes, index, share) {
  const sum = (values) => values.reduce((a, b) => a + b, 0);
  return (sum(sizes.slice(0, index)) + sizes[index] * share) / sum(sizes);
}

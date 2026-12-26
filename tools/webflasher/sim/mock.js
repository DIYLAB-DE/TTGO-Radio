/** Simulated board with the same return values as webflasher/device.js, without a serial port. Its flash is an array in the browser, so a test can compare what is in it afterwards. */

import { FlasherError, PROGRAM, TABLE } from "./core.js";
import { md5Hex } from "./md5.js";

const SECTOR = 0x1000;
const STEPS = 20; // progress messages per part
const MB = 1024 * 1024;

function wait(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

/** Content that is certainly not firmware and different at every address. */
function pattern(length, seed) {
  return Uint8Array.from({ length }, (_, i) => (i * 31 + (i >> 8) * 7 + seed) & 0xff);
}

/**
 * Builds the access to the board from the parameters of the address.
 *
 * board: update (default, TTGO-Radio with stored data), first (another program), blank (erased flash).
 * chip: name of the chip, default ESP32. flash: size in MB, default 16, unknown for an unreadable size.
 * hint: mobile or missing shows the hint for an unsuitable browser.
 * fail: noport, noanswer, noise (first MD5 of the table is wrong), download, damaged, write (error in the middle of the program), unplugged (the same with a pulled cable), verify (a byte in the flash is wrong). Every error occurs once, the next attempt succeeds.
 * time: duration of a write in ms, default 3000.
 *
 * window.mock holds flash, before (the flash at the start) and calls (what was asked of the board).
 * @param {URLSearchParams} params
 */
export function createMock(params) {
  const board = params.get("board") ?? "update";
  const time = Number(params.get("time") ?? 3000);
  let fail = params.get("fail");
  const failsNow = (kind) => {
    if (fail !== kind) return false;
    fail = null;
    return true;
  };
  const mock = { flash: null, before: null, calls: [] };
  window.mock = mock;

  const realFetch = window.fetch.bind(window);
  window.fetch = async (target, options) => {
    const answer = await realFetch(target, options);
    if (!String(target).endsWith(PROGRAM)) return answer;
    if (failsNow("download")) return new Response("", { status: 404 });
    if (!failsNow("damaged")) return answer;
    const data = new Uint8Array(await answer.arrayBuffer());
    data[data.length >> 1] ^= 1;
    return new Response(data);
  };

  async function fillFlash() {
    mock.flash = new Uint8Array(16 * MB).fill(0xff);
    if (board !== "blank") {
      const manifest = await (await realFetch("firmware/manifest.json")).json();
      if (board === "first") mock.flash.set(pattern(2 * MB, 5));
      for (const area of manifest.erase) mock.flash.set(pattern(area.size, 77), area.address);
      for (const file of board === "update" ? manifest.files : []) {
        const data = file.name === TABLE ? new Uint8Array(await (await realFetch(`firmware/${file.path}`)).arrayBuffer()) : pattern(file.size, 9);
        mock.flash.set(data, file.address);
      }
    }
    mock.before = mock.flash.slice();
  }

  async function connectDevice({ log }) {
    mock.calls.push("connect");
    if (mock.flash === null) await fillFlash();
    log("Simulation\n");
    await wait(time / 5);
    if (failsNow("noport")) throw new FlasherError("error.noPort");
    if (failsNow("noanswer")) throw new FlasherError("error.noAnswer");
    const flash = params.get("flash") ?? "16";
    return {
      chip: params.get("chip") ?? "ESP32",
      mac: "00:00:5E:00:53:2A", // from the range reserved for documentation
      flashSize: flash === "unknown" ? null : Number(flash) * MB,
      async md5(address, length) {
        mock.calls.push(`md5 ${address.toString(16)}`);
        await wait(time / 50);
        return failsNow("noise") ? "0".repeat(32) : md5Hex(mock.flash.subarray(address, address + length));
      },
      async write(parts, onProgress) {
        for (const [index, { data, address }] of parts.entries()) {
          mock.calls.push(`write ${address.toString(16)}`);
          mock.flash.fill(0xff, address, address + Math.ceil(data.length / SECTOR) * SECTOR);
          for (let step = 1; step <= STEPS; step += 1) {
            onProgress(index, step / STEPS);
            await wait(time / STEPS / 5);
            if (address === 0x20000 && step === STEPS / 2) {
              mock.flash.set(data.subarray(0, data.length / 2), address);
              if (failsNow("write")) throw new Error("simulated timeout");
              if (failsNow("unplugged")) throw new FlasherError("error.unplugged");
            }
          }
          mock.flash.set(data, address);
          if (address === 0x20000 && failsNow("verify")) mock.flash[address + 100] ^= 1;
        }
      },
      async restart() {
        mock.calls.push("restart");
        await wait(time / 10);
      },
      async close() {
        mock.calls.push("close");
      },
    };
  }

  const hint = params.get("hint");
  return { browserHint: () => (hint ? `browser.${hint}` : null), connectDevice };
}

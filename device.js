/** Access to the board through the serial port of the browser. Only this file knows esptool-js, the page works with the object from connectDevice(). */

import { ESPLoader, Transport } from "./esptool-js/bundle.js";
import { FlasherError, checkBrowser } from "./core.js";

const ROM_BAUD = 115200; // speed of the program in the ROM of the chip
const FAST_BAUD = 921600; // speed for the transfer, a write takes about a fifth of the time it needs with ROM_BAUD
const RESET_MS = 100;
const CLOSE_MS = 2000; // an unplugged port may never finish closing
// Preselection for the port list by the manufacturer of the USB converter: WCH (CH9102 and relatives) and Silicon Labs (CP2104 on older boards). Other devices use the same converters, so chip and flash are checked after connecting.
const CONVERTERS = [{ usbVendorId: 0x1a86 }, { usbVendorId: 0x10c4 }];

let baud = FAST_BAUD; // drops to ROM_BAUD after a failed transfer, the next attempt then asks less of cable and port

function wait(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

/** Key of the hint if this browser or device is not suitable, otherwise null. */
export function browserHint() {
  const mobile = navigator.userAgentData?.mobile === true || /Android|iPhone|iPad|iPod/i.test(navigator.userAgent);
  return checkBrowser({ serial: "serial" in navigator, mobile });
}

/**
 * Lets the user choose the port, starts the download mode of the board and reads chip, MAC address and size of the flash. Nothing is written to the flash, the helper program of esptool-js only runs in the memory of the chip.
 * Must be called from a click, otherwise the browser does not show the port list.
 * @param {{log: (text: string) => void}} options receives the messages of esptool-js
 * @returns {Promise<object>} chip (name), mac, flashSize (bytes, null if unknown), md5(), write(), restart(), close()
 * @throws {FlasherError} error.noPort without a choice, error.noAnswer if the board does not respond, error.unplugged if the cable is pulled
 */
export async function connectDevice({ log }) {
  let port;
  try {
    port = await navigator.serial.requestPort({ filters: CONVERTERS });
  } catch (error) {
    if (error?.name === "NotFoundError") throw new FlasherError("error.noPort");
    throw error;
  }
  const lost = new Promise((resolve, reject) => {
    port.addEventListener("disconnect", () => reject(new FlasherError("error.unplugged")), { once: true });
  });
  lost.catch(() => {});
  // esptool-js only notices a pulled cable when its own waiting time is over
  const guarded = (work) => Promise.race([work, lost]);

  const transport = new Transport(port, false);
  const terminal = { clean() {}, writeLine: (text) => log(`${text}\n`), write: log };
  const loader = new ESPLoader({ transport, baudrate: baud, romBaudrate: ROM_BAUD, terminal, debugLogging: false });

  const close = async () => {
    try {
      await Promise.race([transport.disconnect(), wait(CLOSE_MS)]);
    } catch (error) {
      log(`Closing the port: ${error}\n`);
    }
  };
  // RTS holds the chip in reset, DTR stays off so that it starts the program instead of the download mode. Both lines have to be set in one call: Transport.setRTS() restores the last state of DTR, which is on after connecting.
  const restart = async () => {
    try {
      await guarded(transport.setSignals(false, true));
      await wait(RESET_MS);
      await guarded(transport.setSignals(false, false));
    } catch (error) {
      log(`Restart: ${error}\n`);
    }
  };

  try {
    await guarded(loader.main());
    const size = await guarded(loader.detectFlashSize());
    return {
      chip: loader.chip.CHIP_NAME,
      mac: (await guarded(loader.chip.readMac(loader))).toUpperCase(),
      flashSize: size ? loader.flashSizeBytes(size) : null,
      /** MD5 of an area of the flash in lower-case hexadecimal digits, calculated by the board. */
      async md5(address, length) {
        return String(await guarded(loader.flashMd5sum(address, length))).toLowerCase();
      },
      /**
       * Writes the parts one after the other. Only the sectors that a part covers are erased.
       * @param {{data: Uint8Array, address: number}[]} parts
       * @param {(index: number, share: number) => void} onProgress part and its finished share between 0 and 1
       */
      async write(parts, onProgress) {
        try {
          await guarded(loader.writeFlash({
            fileArray: parts.map(({ data, address }) => ({ data, address })),
            flashMode: "keep",
            flashFreq: "keep",
            flashSize: "keep",
            eraseAll: false,
            compress: true,
            reportProgress: (index, written, total) => onProgress(index, total > 0 ? written / total : 0),
          }));
        } catch (error) {
          if (!(error instanceof FlasherError)) baud = ROM_BAUD;
          throw error;
        }
      },
      restart,
      close,
    };
  } catch (error) {
    log(`${error}\n`);
    // With a known chip the connection was up, so the failure belongs to the higher speed
    if (loader.chip) baud = ROM_BAUD;
    // The attempt may have started the download mode, without a restart the display would stay dark
    await restart();
    await close();
    throw error instanceof FlasherError ? error : new FlasherError("error.noAnswer");
  }
}

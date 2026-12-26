# Development

**Language / Sprache: English | [Deutsch](DEVELOPMENT.de.md)**

[TTGO-Radio](../README.md) > [Documentation](../README.md#documentation) > Development

[Requirements](#requirements) | [Building and flashing](#building-and-flashing) | [Structure](#structure) | [Tools](#tools) | [Serial console](#serial-console) | [Interface](#interface-of-the-web-interface) | [Station list](#station-list) | [Screenshot](#screenshot) | [Formatting](#formatting)

This page is for everyone who wants to build or change the firmware. Why the parts are arranged as they are is explained in [How it works](HOW-IT-WORKS.md).

> All comments in the code are in English. The log, the serial console and the output of the tools are in German.

## Requirements

- **ESP-IDF 5.5.x**, best installed with the [Espressif Installation Manager](https://github.com/espressif/idf-im-ui) (EIM). `tools/idf.sh` activates the newest 5.5 version installed there. With another kind of installation, activate its environment beforehand (`. ./export.sh` in the folder of the IDF), `tools/idf.sh` then uses it. Other versions of the IDF are rejected when building.
- **For the tools:** Python 3 with `pyserial` (serial recording) and `Pillow` (preview pictures, fonts), plus `gcc` with `libasan` and `libubsan` for the checks on the PC. On some distributions these two are separate packages.
- **On Linux** the user account must be in the group `dialout` so that the serial port can be reached without `sudo`. The name of the group differs between distributions.

The MP3 decoder is loaded as a component into `managed_components/` during the first build. For that the computer needs the internet once.

The scripts in `tools/` are written for Linux and have only been used there. On Windows and macOS you can call `idf.py` directly in the activated environment of the IDF.

## Building and flashing

```bash
tools/idf.sh build
```

```bash
tools/idf.sh -p /dev/ttyACM0 -b 921600 flash
```

`tools/idf.sh` passes all arguments on to `idf.py`. If several boards are connected, a path under `/dev/serial/by-id/` picks out a particular one. Boards with the USB converter CH9102 appear there as `usb-1a86_USB_Single_Serial_*`, older boards have another converter.

After changes to `sdkconfig.defaults`, delete the file `sdkconfig` first, otherwise the old values still apply.

The flash is completely divided up (`partitions.csv`):

| Area | Address | Size | Content |
|---|---|---|---|
| bootloader | `0x1000` | up to 28 KB | starts the program |
| partition table | `0x8000` | 4 KB | the division shown here |
| `nvs` | `0x9000` | 92 KB | Wi-Fi, pairing, settings |
| `factory` | `0x20000` | 15.8125 MB | the program, currently around 1.6 MB |
| `stations` | `0xFF0000` | 64 KB | station list, two places of 32 KB each |

`flash` writes bootloader, partition table and program. The areas `nvs` and `stations` stay as they are.

## Structure

| File | Task |
|---|---|
| `main/main.c` | order of the start |
| `main/app.c` | controller: buttons, views, rules for playback |
| `main/radio.c` | pipeline: stream, buffers, decoder, sound for Bluetooth |
| `main/stream.c` | HTTP and ICY client (also runs on the PC) |
| `main/decoder.c` | Helix MP3 decoder, volume, sample rate converter (also runs on the PC) |
| `main/bt_audio.c` | A2DP source, device search, AVRCP keys, volume of the device |
| `main/net.c` | Wi-Fi as a station, setup through an access point |
| `main/web.c`, `main/www/index.html` | web interface and its interface to the radio |
| `main/ui_draw.c`, `main/gfx.c`, `main/fonts.c` | layouts, text output, fonts (also run on the PC) |
| `main/lcd.c` | display driver (ST7789 over SPI), also reads back for the screenshot |
| `main/I18n.c`, `main/Strings_*.c` | texts in German and English |
| `main/settings.c` | stored values and station list |
| `main/console.c` | diagnostics over the serial interface |
| `main/board.h` | pins, name and version |
| `webflasher/` | web page that installs the firmware from the browser, see [Web flasher](#web-flasher) |

All ways to operate the radio (buttons, web interface, console, keys on the speaker) send events to the controller in `app.c`. Only its task changes the state.

The path of the sound: `radio.c` fetches the stream in one task and fills a buffer for MP3 data. A second task decodes from it, converts to 44.1 kHz stereo and fills a small buffer for sound. The Bluetooth stack fetches the sound from there at its own pace with `radio_pcm_read()`. This function must never block.

### Texts and languages

Every text a user sees is in one of the modules `Strings_<module>.h/.c`, with a key and the German and English wording. In the code it is fetched with `STR(key)` or `STRF(buf, key, ...)`. Every key carries the identifier of its module in the upper byte, so a single `STR()` is enough for all modules.

The web interface has its own dictionary `I18N` in `index.html` with `t()` and `tf()`.

`tools/uisim/run.sh` checks on every run whether all display texts fit into their field in both languages and whether the placeholders match.

### Memory

Without PSRAM, memory is the bottleneck. The most important settings are commented in `sdkconfig.defaults` (no Bluetooth Low Energy, small Wi-Fi buffers, Bluetooth memory only on demand) and in `main/radio.c` (sizes of the buffers). Rarely used texts and lists are kept in the slow RTC memory with `RTC_SLOW_ATTR`, which is almost full. Measured values are under [How it works](HOW-IT-WORKS.md#measured-values).

Anyone who changes something here should compare the commands `s` and `t` of the console before and after, when stopped and during playback.

## Tools

| Call | Purpose |
|---|---|
| `tools/mon.py 5` | read the serial port for 5 seconds without restarting the board |
| `tools/mon.py 2 s t` | send commands to the console, then read for 2 seconds |
| `tools/uisim/run.sh` | draw the display on the PC (`tools/uisim/out/`) and check the texts |
| `tools/uisim/out/uisim fuzz 3000` | random test of the drawing routines |
| `tools/uisim/out/uisim reste 3000` | checks with random content that nothing of the previous picture is left after a change, included in `run.sh` |
| `tools/uisim/out/uisim symbole` | checks that the icons next to the buttons are centred and stay in the same place on the glass when the picture is rotated, included in `run.sh` |
| `tools/uisim/docs.sh` | create the display pictures of this documentation anew |
| `tools/webmock.py` | stand-in for the radio, for working on the web interface |
| `tools/webmock.py 8765 sta demo` | the same with the sample data of this documentation |
| `tools/streamtest/run.sh URL 5` | test stream client and decoder on the PC against a station for 5 seconds |
| `tools/streamtest/fuzz_server.py` | test server with broken answers |
| `tools/webflasher/webflasher.py build` | put together the web flasher and the files for the release from the last build |
| `tools/webflasher/webflasher.py serve` | open the web flasher on your own computer, also with a simulated board |
| `tools/webflasher/webflasher.py compare ADDRESS` | compare the published page with your own |
| `tools/webflasher/test_webflasher.py` | tests of the web flasher without a board, in Chrome and Firefox if installed |
| `python3 tools/mkfont.py` | create the fonts anew. Needs Pillow, Inter and Font Awesome 4, their paths are at the top of the script |

`tools/mon.py` finds the port by itself as long as exactly one board with the USB converter CH9102 is connected. Otherwise set the port with the environment variable `RADIO_PORT`:

```bash
RADIO_PORT=/dev/ttyACM0 tools/mon.py 2 s
```

### Web flasher

`build` checks the result of `tools/idf.sh build` and writes to `tools/webflasher/out/`: the finished web page to `site`, and the files `TTGO-Radio-<version>-full.bin` and `TTGO-Radio-<version>-update.bin` to `release`. Both contain exactly the bytes that the page writes as well. After that, `serve` shows the page at `http://localhost:8642/`, where it writes to a connected board. At `http://localhost:8642/_sim/` the same page runs with a simulated board.

```bash
tools/webflasher/webflasher.py build
```

```bash
tools/webflasher/webflasher.py serve
```

The page recognises an update by the partition table: if its checksum on the board matches its own, it only writes the program from `0x20000`. Otherwise it empties `nvs` and `stations` and writes the bootloader, the program and, last of all, the partition table. That way an interrupted attempt counts as a first installation again the next time. A change to `partitions.csv` therefore turns every update into a first installation.

## Serial console

115200 baud, `h` shows the list of commands. Log and answers are in German.

| Command | Effect |
|---|---|
| `s` | state of Wi-Fi, Bluetooth and playback, free memory |
| `t` | tasks with stack reserve and computing time |
| `n`, `p`, `play N`, `stop`, `go` | change the station (`N` is the slot, counted from 0), stop and start playback |
| `v N` | volume |
| `scan`, `devs`, `sel N`, `forget` | search for, list, choose and forget Bluetooth devices |
| `ap`, `apoff` | start and end the setup through the access point |
| `btn t`, `btn b`, `btn T`, `btn B`, `btn x` | simulate buttons: upper short, lower short, hold upper, hold lower, both |
| `sink 1`, `sink 0` | test sink in place of a Bluetooth device, measures level and delivery rate. Rests while a device is connected |
| `lang de`, `lang en` | language |
| `flip`, `lcd` | rotate the picture, show a test pattern |
| `http GET /api/status` | query the radio's own web interface, without Wi-Fi |
| `wifireset` | delete the stored Wi-Fi |
| `reboot` | restart |

The log contains the name of the Wi-Fi and addresses of devices. Remove both before you publish a recording.

## Interface of the web interface

| Path | Content |
|---|---|
| `GET /` | the page |
| `GET /api/status` | state as JSON |
| `GET /api/stations`, `POST /api/stations` | read and replace the whole station list, format see [Station list](#station-list) |
| `POST /api/stations/order` | sort: revision, then 70 lines with the previous slots from 0 in their new order |
| `POST /api/station` | change one slot: one line each for revision, slot from 0, short name, name, address and favourite. Three empty texts and `0` empty the slot |
| `POST /api/cmd?c=...` | commands: `next`, `prev`, `play`, `stop`, `toggle`, `vol`, `fav` (0 or 1, step through favourites only), `flip`, `bright` (brightness of the display, 5 to 100), `lang`, `btscan`, `btsel`, `btforget`, `setup`, `restart` |
| `GET /api/bt` | results of the Bluetooth search |
| `GET /api/screenshot` | content of the display as a BMP file, 240x135 pixels with 16 bits, 64,866 bytes. If no picture can be taken, the radio answers with 503 and a text |
| `GET /api/wifiscan` | networks found |
| `POST /api/wifi` | new Wi-Fi credentials |

The web interface has no password. The access point of the setup is open, the Wi-Fi password travels unencrypted over the air.

The radio only accepts changes (all `POST` requests) from a web page it has delivered itself. For this it compares the headers `Origin` and `Host` and rejects a foreign page with 403. Programs such as `curl` do not send an `Origin` header and are not affected. There is no protection against a foreign page that redirects its own server name to the address of the radio (DNS rebinding).

## Station list

The text begins with a line that contains only the revision. It is followed by exactly 70 lines of the form `short name<TAB>name<TAB>address<TAB>0|1`, the last field marks a favourite. An empty slot has three empty texts and `0`. The limits are 23, 63 and 255 bytes of UTF-8 without control characters.

Every change names the revision it is based on. The radio answers with 200 and the new revision, with 400 and the reason if something is wrong with the data, with 409 if the revision is out of date and with 500 if saving fails.

The partition `stations` holds two banks of 32 KB each. The radio always writes to the free one. The header with the checksum comes last, until then the old bank is valid, also after a power failure. Reading takes place directly from the flash, the list does not take up any memory. While a sector is being erased, both cores stand still for a short time, so a pause of 100 ms follows each one (`ERASE_PAUSE_MS` in `main/settings.c`).

The file format for export and import is checked and created by the browser alone: `format`, `version` and `stations` with 70 entries of `slot` (from 1), `shortName`, `name`, `url` and `preset`.

## Screenshot

The picture is read back from the memory of the display and therefore also shows drawing errors. Colour order, offset on the glass and rotation cannot be seen, the picture is always upright. The ST7789 returns the data over the same line on which it receives it (GPIO19). It is read at 2.5 MHz through a second access to the SPI bus.

The web server requests three rows at a time with `app_screenshot_read()`, they are read in the task of the controller. The controller does not draw between the first and the last block. If the next block is more than 2 seconds late or the capture takes longer than 6 seconds, it continues to draw by itself. Before each block, the web server waits until enough memory is free (`wait_for_heap()` in `main/web.c`), because data that has not been sent yet would otherwise use up the reserve of the audio path during playback. The browser creates the PNG.

## Formatting

Indentation and braces are defined in `.clang-format`. `clang-format` is one of the tools of the IDF (esp-clang). If it is missing, `idf_tools.py install esp-clang` installs it.

```bash
~/.espressif/tools/esp-clang/*/esp-clang/bin/clang-format -i main/radio.c
```

`main/fonts.c` and `main/fonts.h` are generated files and excluded through `.clang-format-ignore`.

[Back to top](#development) | [Documentation](../README.md#documentation) | [How it works](HOW-IT-WORKS.md) | [Licences](LICENSES.md)

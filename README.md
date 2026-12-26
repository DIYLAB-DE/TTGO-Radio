# TTGO-Radio

**Language / Sprache: English | [Deutsch](README.de.md)**

[Web flasher](https://diylab-de.github.io/TTGO-Radio/) | [Installation](docs/INSTALLATION.md) | [User guide](docs/USER-GUIDE.md) | [Web interface](docs/WEB-INTERFACE.md) | [How it works](docs/HOW-IT-WORKS.md) | [Troubleshooting](docs/TROUBLESHOOTING.md)

TTGO-Radio turns a LilyGO TTGO T-Display into an internet radio. The small board with its built-in display and two buttons is all the hardware there is: no amplifier, no sound card, no soldering. It fetches the station over Wi-Fi, decodes it, **sends** the sound over Bluetooth to your speaker or headphones and serves its own web interface at the same time.

## Install: [open the web flasher in the browser](https://diylab-de.github.io/TTGO-Radio/)

Connect the board to a computer by USB, open the page in Chrome, Edge or Firefox and click **Connect**. Apart from the browser you need no program, and writing the firmware takes less than a minute. Every step with pictures: [Install with the web flasher](docs/INSTALLATION.md#install-with-the-web-flasher).

[<img src="docs/images/radio.jpg" alt="TTGO-Radio on a T-Display while playing" width="720">](docs/USER-GUIDE.md)

> **Check the version before you buy:** the T-Display is sold with 4 MB and with 16 MB of flash. TTGO-Radio needs the version with **16 MB**. It does not start on a board with 4 MB. You need the plain T-Display with the ESP32, not the T-Display-S3 or another model of the series.

| Order number (SKU) | Name in the shop | What it is | For TTGO-Radio |
|---|---|---|---|
| **Q125-A** | 16MB | board without a case | suitable |
| **K198-A** | 16MB With Shell Soldered | board with a case | suitable |
| **K164-A** | 16MB With Shell Non-Soldered | board with a case | suitable |
| Q224-A | 4MB | board without a case | **not** suitable |
| K163-A | 4MB With Shell | board with a case | **not** suitable |

The order numbers come from the [LilyGO shop](https://lilygo.cc/products/t-display), as of December 2026. The 4 MB version is preselected there. The shop does not explain what "Soldered" refers to, presumably the pin headers. The radio does not need them. Technical data, pinout and schematic are in the [LilyGO wiki](https://wiki.lilygo.cc/products/t-display-series/t-display/). **Careful: the order number shown there, Q224-A, is the 4 MB version and therefore the wrong board.**

On this page: [What makes it special](#what-makes-it-special) | [What it can do](#what-it-can-do) | [Pictures](#pictures) | [Quick start](#quick-start) | [Case and battery](#case-and-battery) | [How it works](#how-it-works) | [Documentation](#documentation) | [Limits](#limits-of-this-version) | [Licence](#licence)

## What makes it special

An ESP32 can play internet radio, and it can send sound over Bluetooth. The hard part is doing both at once on this board, with nothing added to it. Four jobs run at the same time on one small chip: **receiving** the stream over Wi-Fi, **decoding** the MP3 data, **sending** the finished sound over Bluetooth and answering your phone as a **web server**. This is what they have to share:

| What is there | How much |
|---|---|
| Memory of the chip | 520 KB, without the additional memory chip (PSRAM) that many other boards carry |
| Free once Wi-Fi, Bluetooth and web server have started | 83 KB, measured |
| Free while a station is playing | usually 39 KB, measured |
| For comparison: one second of finished sound | 172 KB, calculated |
| For comparison: one complete picture of the display | 63 KB, calculated |
| Antennas for Wi-Fi and Bluetooth | one, both take turns |

Not even one second of finished sound fits into the free memory. That it plays nevertheless comes from many small decisions:

- **The reserve is kept where it is small.** The radio stores half a second of music while it is still compressed as MP3. Only 52 milliseconds are kept as finished sound.
- **A bad connection does not bring it down.** While headphones were carried into the cellar and back, the Bluetooth link stalled twice for about half a minute. The free memory never fell below 15.1 KB, both connections held, and the sound data flowed again by itself. In an earlier version only 2.9 KB were left in such a test.
- **70 stations take up no memory.** The list stays in the flash and is read directly from there. The page of the web interface does the same.
- **The numbers can be checked.** [How it works](docs/HOW-IT-WORKS.md) says where they come from: measured on the board, calculated or read in the source code. What has not been tested is listed as well, under [Limits](#limits-of-this-version).

## What it can do

- **Internet radio in MP3**, mono and stereo, with the title of the current song if the station sends it. 70 stations are already stored, ten of them as favourites.
- **Sound over Bluetooth**: search for a speaker or headphones, pair once, and from then on the radio connects by itself. If the device allows it, the radio sets the device's own volume.
- **Operation with two buttons**: a short press changes the station, holding changes the volume, both together open the menu.
- **Web interface** for phone and computer: edit, sort, export and import the stations, search for Bluetooth devices, change the Wi-Fi, set the brightness, save a screenshot.
- **Setup without a computer**: the radio opens its own Wi-Fi, you enter your network on the phone.
- **English and German**, switchable on the device and in the web interface.
- **Quiet display** without animations. Only the level meter moves with the sound.

## Pictures

From installing to your own station list. The display pictures were made on a PC with the drawing code of the radio, enlarged threefold. Web flasher and web interface show sample data. A click on a picture opens it in full size.

| 1. Install from the browser | 2. Enter your Wi-Fi on the phone |
|---|---|
| [<img src="docs/images/flasher-start-en.png" alt="Start page of the web flasher with the button to connect" width="480">](docs/images/flasher-start-en.png) | [<img src="docs/images/web-setup-en.png" alt="Wi-Fi setup on the phone with the networks found" width="240">](docs/images/web-setup-en.png) |

| 3. Choose a speaker | 4. Listen | 5. Volume: hold a button |
|---|---|---|
| [![List of Bluetooth devices found](docs/images/display-devices-en.png)](docs/images/display-devices-en.png) | [![Main view while playing](docs/images/display-main-en.png)](docs/images/display-main-en.png) | [![Volume view](docs/images/display-volume-en.png)](docs/images/display-volume-en.png) |
| **Menu: both buttons** | **Instructions for the Wi-Fi setup** | **Info page with the address** |
| [![Menu](docs/images/display-menu-en.png)](docs/images/display-menu-en.png) | [![Instructions for the Wi-Fi setup](docs/images/display-setup-en.png)](docs/images/display-setup-en.png) | [![Info page with address and version](docs/images/display-info-en.png)](docs/images/display-info-en.png) |

| 6. Operate it from the phone | 7. Edit stations, find speakers | 8. Import your own list |
|---|---|---|
| [<img src="docs/images/web-phone-en.png" alt="Web interface on the phone with the current station and the station list" width="240">](docs/images/web-phone-en.png) | [<img src="docs/images/web-edit-en.png" alt="Form for a station with short name, name and address" width="240">](docs/images/web-edit-en.png)<br>[<img src="docs/images/web-bluetooth-en.png" alt="Bluetooth section with the devices found" width="240">](docs/images/web-bluetooth-en.png) | [<img src="docs/images/web-import-en.png" alt="Preview of an imported station list before saving" width="240">](docs/images/web-import-en.png) |

## Quick start

1. **Install the firmware.** Connect the board to a computer by USB and open the [web flasher](https://diylab-de.github.io/TTGO-Radio/). This does not work with a phone or tablet. The other ways, the files from the [latest release](https://github.com/DIYLAB-DE/TTGO-Radio/releases/latest) with `esptool` and building it yourself, are described in [Installation](docs/INSTALLATION.md#install-with-the-web-flasher), along with the exact steps.
2. **Check the language.** The radio starts in English. To switch to German, use the entry **Language: English** in the menu.
3. **Set up the Wi-Fi.** Choose the Wi-Fi **TTGO-Radio** on your phone, open `http://192.168.4.1` in the browser, choose your network and enter the password.
4. **Pair a speaker.** Put the speaker or the headphones into pairing mode, choose **Find Bluetooth device** in the menu and select the device.

About a second after the Bluetooth connection is up, the radio starts the first station.

| Button | Effect |
|---|---|
| press briefly | next or previous station |
| hold | volume up or down |
| both together | menu |

## Case and battery

**Case.** LilyGO also sells the board with a case, see the order numbers at the top of this page. For the board without a case there is a model for 3D printing: [LILYGO TTGO - Ultraslim Enclosure](https://makerworld.com/en/models/2501807-lilygo-ttgo-ultraslim-enclosure) by BAUGR STUDIO on MakerWorld. According to its page, the lid snaps on without screws, and the USB port and the buttons stay accessible. It is the work of another author, not part of this project, and intended for personal use only.

**Battery.** Running on a battery is possible. According to LilyGO, the board has a connector with a pitch of 1.25 mm for a single-cell LiPo battery and a charging circuit that charges it over USB. This has not been tested with this firmware yet, and the display does not show a charge level. Compare the polarity before you plug a battery in. More on this: [Does it run on a battery?](docs/TROUBLESHOOTING.md#common-questions)

## How it works

```mermaid
%%{init: {"flowchart": {"rankSpacing": 32, "nodeSpacing": 36, "subGraphTitleMargin": {"top": 4, "bottom": 18}}}}%%
flowchart TB
    ST([Station on the internet]) -->|MP3 over Wi-Fi| NET
    subgraph BOARD["T-Display with the ESP32"]
        NET["Fetch the stream<br>take out the song titles"] --> B1[("MP3 buffer<br>8 KB, half a second")]
        B1 --> DEC["Decode MP3<br>44.1 kHz stereo"]
        DEC --> B2[("Sound buffer<br>9 KB, 52 ms")]
        B2 --> BT["Bluetooth source<br>compress and send"]
        BTN[Two buttons] --> CTL["Controller<br>one place decides"]
        CTL --> DSP[Display]
        CTL <--> WEB[Web server]
        CTL -->|which station| NET
    end
    BT -->|sound over Bluetooth| SP(["Speaker,<br>headphones"])
    WEB <-->|web page over Wi-Fi| PH([Phone or computer])
```

**Wi-Fi and the shared antenna.** The radio joins your home network like any other device. If it does not know one yet, it opens its own Wi-Fi, and you choose your network on the phone. Wi-Fi and Bluetooth use the same band at 2.4 GHz, and the chip has only one antenna for them. It switches back and forth so quickly that both seem to run at the same time. What is lost in between is sent again. Details: [One antenna](docs/HOW-IT-WORKS.md#one-antenna-for-two-radio-systems), [Getting into the Wi-Fi](docs/HOW-IT-WORKS.md#getting-into-the-wi-fi)

**Fetching the stream and keeping a reserve.** A station is a download that never ends. The radio requests it the way a browser requests a page, follows redirects and playlists and picks out the song titles that are mixed in with the sound. The MP3 data goes into a buffer of 8 KB. That is half a second of music, enough to bridge short gaps in the reception. Details: [The path of the sound](docs/HOW-IT-WORKS.md#the-path-of-the-sound), [Fetching the stream](docs/HOW-IT-WORKS.md#fetching-the-stream)

**Decoding MP3.** The decoder turns the compressed data into finished sound and converts it to 44.1 kHz stereo, whatever the station sends. The computing power is not the difficulty, this takes about a fifth of one of the two processor cores. But the decoder is the largest single user of memory with 30 KB. It is therefore only loaded while something is playing. Details: [The decoder only when it is needed](docs/HOW-IT-WORKS.md#the-decoder-only-when-it-is-needed)

**Sending the sound over Bluetooth.** The radio is not a Bluetooth speaker, it is the other side: the **source**, like a phone that plays music. It searches for the speaker, pairs with it, opens the audio channel, compresses the sound again for the transmission and sends it. A source has to deliver in an even rhythm, about every 30 milliseconds, no matter what the internet is doing. This rhythm therefore sets the pace for everything before it: only when Bluetooth has taken some sound does the decoder continue, and only when the decoder has made space does the radio fetch more from the station. If packets do not get through, a brake keeps them from filling up the memory. Details: [The radio as a Bluetooth source](docs/HOW-IT-WORKS.md#the-radio-as-a-bluetooth-source), [Two clocks](docs/HOW-IT-WORKS.md#two-clocks), [When the radio link stalls](docs/HOW-IT-WORKS.md#when-the-radio-link-stalls)

**Web server and web interface.** The radio delivers its web interface itself, without an app and without a service on the internet. The page of 47 KB is sent directly from the flash. Sorting, searching and checking an imported file are done by the browser. The radio answers one request after another and keeps no more than three connections open, so that visitors do not use up its memory. Details: [A web interface without extras](docs/HOW-IT-WORKS.md#a-web-interface-without-extras)

**Controller and display.** Buttons, web interface and the keys on the speaker only drop off messages, and a single place in the program decides what happens. It also draws the display. As a complete picture would take up too much memory, only the fields that have changed are drawn, in strips of four rows. Details: [Overview](docs/HOW-IT-WORKS.md#overview), [A display without a picture memory](docs/HOW-IT-WORKS.md#a-display-without-a-picture-memory)

## Documentation

| Topic | Page |
|---|---|
| Board, firmware, first start, Wi-Fi and speaker | [Installation](docs/INSTALLATION.md) |
| Buttons, views, icons and menu | [User guide](docs/USER-GUIDE.md) |
| Station list, favourites, export and import, screenshot | [Web interface](docs/WEB-INTERFACE.md) |
| Wi-Fi, Bluetooth, web interface and MP3 at the same time on a small chip | [How it works](docs/HOW-IT-WORKS.md) |
| Building, structure of the code, tools, interface | [Development](docs/DEVELOPMENT.md) |
| When something does not work | [Troubleshooting](docs/TROUBLESHOOTING.md) |
| Origin and licences of third-party parts | [Licences](docs/LICENSES.md) |
| What is new in each version | [Changelog](CHANGELOG.md) |

## Limits of this version

- **MP3 only.** Stations in AAC or other formats are rejected with a message. Stations that send MP3 without a fixed bitrate ("free format") stay silent.
- **Sound only over Bluetooth.** The firmware does not use the I2S bus. An external DAC or an amplifier connected to the board stays silent, see [Common questions](docs/TROUBLESHOOTING.md#common-questions).
- **https is unreliable.** The encryption needs more memory in one piece than is free while playing. The sound of such stations breaks off every few seconds. Of the 70 stored stations this affects one, JazzRadio 106.8.
- **The web interface has no password.** Anyone in your Wi-Fi can operate the radio. It does not belong on the internet, so do not set up port forwarding to it.
- **The Wi-Fi for the setup is open.** During the setup your Wi-Fi password travels unencrypted over the air.
- **2.4 GHz only.** The ESP32 does not know Wi-Fi at 5 GHz.
- **Tested with two devices.** So far the radio has run with one Bluetooth speaker and one pair of headphones. Other devices should work, but have not been tried.
- **Not everything has been tested.** The longest observed playback was five hours. Judging the sound over a long time, playback with poor Wi-Fi reception, the keys of the speaker and running on a battery are still open.
- **Log and serial console are in German.** They are meant for development and are not needed for listening.

## Licence

The source code of TTGO-Radio is licensed under the [GPL-3.0](LICENSE) with [additional permissions](ADDITIONAL-PERMISSION.md) that allow passing it on combined with the Helix MP3 decoder and with the libraries for Wi-Fi, Bluetooth and the processor that ESP-IDF supplies only as binary files. Libraries, fonts and icons keep their own licences, see [Licences](docs/LICENSES.md).

[Back to top](#ttgo-radio) | [Installation](docs/INSTALLATION.md) | [User guide](docs/USER-GUIDE.md) | [How it works](docs/HOW-IT-WORKS.md)

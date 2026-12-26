# Installation

**Language / Sprache: English | [Deutsch](INSTALLATION.de.md)**

[TTGO-Radio](../README.md) > [Documentation](../README.md#documentation) > Installation

[What you need](#what-you-need) | [Web flasher](#install-with-the-web-flasher) | [esptool](#install-with-esptool) | [Build it yourself](#build-it-yourself) | [First start](#first-start) | [Wi-Fi](#set-up-the-wi-fi) | [Speaker](#pair-a-speaker)

## What you need

- A **LilyGO TTGO T-Display** with the ESP32 and **16 MB of flash**. In the [LilyGO shop](https://lilygo.cc/products/t-display) this is the order number **Q125-A**, or K198-A and K164-A with a case (as of December 2026). The board is also sold with 4 MB (Q224-A and K163-A), the radio does not start on that one.
- A USB cable that carries data. Many charging cables only carry power, the computer then does not find the board.
- A Bluetooth speaker or Bluetooth headphones. A phone does not work as a receiver: phones send sound over Bluetooth, but as a rule they do not accept it.
- A Wi-Fi at 2.4 GHz with access to the internet.
- A computer for installing the firmware, and a phone or computer for setting up the Wi-Fi.

After the installation the radio only needs power, no computer. The power comes over USB or from a battery. Running on a battery has not been tested with this firmware yet, see [Common questions](TROUBLESHOOTING.md#common-questions).

## Install with the web flasher

This is the easiest way and the recommended one, for the first time and for every update. The web flasher is a web page that writes the finished firmware to the board from the browser. There is no file to download, and apart from the browser you need no program. Only if the computer does not recognise the board, it may still lack a driver, see [Troubleshooting](TROUBLESHOOTING.md#installing).

You need a computer with a current version of **Chrome, Edge or Firefox**. It does not work with Safari, a phone or a tablet. So far the first installation and the update have been tested on a board with Firefox on Linux.

**[TTGO-Radio web flasher](https://diylab-de.github.io/TTGO-Radio/)**

### Step by step

1. Connect the board to the computer with a USB data cable and open the page. Choose the language at the top right.
2. Click **Connect**. The browser shows a window with the ports. Choose **USB Single Serial**, on older boards **CP2104 USB to UART Bridge Controller**, and confirm the choice.
3. The page checks the board. If it does not have 16 MB of flash or has the wrong chip, the page says so and leaves everything as it is.
4. Read what the page is going to do and click **Install update** or **Delete and install**. Only then does it write to the board.
5. Leave the cable plugged in and the page open until **Finished** appears. This takes less than a minute, the display stays dark for that time.

<img src="images/flasher-start-en.png" alt="Start page of the web flasher with the steps and the button to connect" width="560">

After the first installation, continue with [First start](#first-start). After an update the radio plays as before.

### What happens to the stored data

The page recognises from the board itself whether TTGO-Radio is already on it and shows this before it writes.

| | Update | First installation |
|---|---|---|
| When | TTGO-Radio is already on the board | the board is new or carries another program |
| Wi-Fi, Bluetooth device, station list and settings | are kept | are deleted, the radio starts from scratch |
| Export the station list beforehand | not necessary | only if a TTGO-Radio is already running on the board |

<img src="images/flasher-update-en.png" alt="The web flasher has found a board with TTGO-Radio and offers an update" width="560">

Before the first installation the page asks for a confirmation, until then the button is locked. It does not make a copy of the present program.

<img src="images/flasher-first-en.png" alt="The web flasher announces the first installation and asks for confirmation to delete" width="560">

If the page announces the first installation although TTGO-Radio is running on the board, click **Cancel** and [export your station list first](WEB-INTERFACE.md#export-and-import). This can happen if the firmware on the board divides the flash differently.

### If the installation breaks off

If the cable is pulled or the page is closed while it is writing, the radio does not start afterwards. This does no harm to the board: connect it again and repeat the installation. If it was an update, the stored data is kept even then. More help is available in [Troubleshooting](TROUBLESHOOTING.md#installing).

The next two sections describe the other ways: the files from the release with `esptool`, and building the firmware yourself.

## Install with esptool

The program `esptool` from Espressif writes the firmware from the command line. It needs Python 3. Install it once:

```bash
python3 -m pip install esptool
```

### Check the board

Connect the board and query its flash:

```bash
esptool flash-id
```

The output must contain the line `Detected flash size: 16MB`. If it says `4MB`, the board does not suit this radio.

If several boards are connected, name the port, for example `esptool --port /dev/ttyACM0 flash-id` on Linux or `esptool --port COM5 flash-id` on Windows. The port belongs in front of the command, also in the commands further down. If the computer does not find a port at all, see [Troubleshooting](TROUBLESHOOTING.md#installing).

> The `esptool` commands on this page are written for version 5. Version 4 is called `esptool.py` and spells the commands with an underscore: `flash_id`, `write_flash`, and `--erase-all` stays the same.

### Choose the file

The [latest release](https://github.com/DIYLAB-DE/TTGO-Radio/releases/latest) contains two files. Which one you need depends on whether TTGO-Radio is already on the board.

| File | Use | Address | Stored data |
|---|---|---|---|
| `TTGO-Radio-v26.12.26-full.bin` | first installation, or starting over | `0x0` | is deleted |
| `TTGO-Radio-v26.12.26-update.bin` | new version on a board that already runs TTGO-Radio | `0x20000` | is kept |

Stored data means the Wi-Fi, the paired Bluetooth device, the station list and all settings.

### First installation

```bash
esptool --baud 921600 write-flash --erase-all 0x0 TTGO-Radio-v26.12.26-full.bin
```

The option `--erase-all` clears the whole flash first, so nothing of an earlier program is left. If the radio was already on the board, export your station list beforehand, see [Web interface](WEB-INTERFACE.md#export-and-import).

### Update

```bash
esptool --baud 921600 write-flash 0x20000 TTGO-Radio-v26.12.26-update.bin
```

Do not use `--erase-all` here, it would delete the stored data. The address has to be right: the update file only contains the program and does not start at `0x0`.

After writing, the board restarts by itself. If the transfer breaks off, leave out `--baud 921600`, the transfer is then slower but less demanding.

## Build it yourself

Building needs ESP-IDF 5.5 and the source code of the radio:

```bash
git clone https://github.com/DIYLAB-DE/TTGO-Radio.git
```

```bash
cd TTGO-Radio
```

On Linux, two commands are enough after that:

```bash
tools/idf.sh build
```

```bash
tools/idf.sh -b 921600 flash
```

`flash` writes the program and the partition table and keeps the stored data. What has to be installed for this and how the scripts work is described in [Development](DEVELOPMENT.md#requirements).

## First start

The radio starts in **English**. To switch to German:

1. Press both buttons together. The menu opens.
2. Press the lower button five times until **Language: English** is marked.
3. Press the upper button. The entry now reads **Sprache: Deutsch**.
4. Press both buttons together to leave the menu.

The web interface has a language selector at the top, on the setup page as well. It is the same setting, both always switch together.

The English pages of this documentation use the English texts of the radio. After switching to German, the display and the web interface show the German ones, for example **Bluetooth-Gerät suchen** instead of **Find Bluetooth device**.

Without a stored Wi-Fi the radio shows the instructions for the setup right away:

![Display during the setup with the name of the Wi-Fi, the address and the MAC address](images/display-setup-en.png)

## Set up the Wi-Fi

1. On your phone, choose the Wi-Fi **TTGO-Radio**. It has no password. If the phone complains that this Wi-Fi has no internet, stay connected anyway.
2. Open the address `http://192.168.4.1` in the browser.
3. Tap your network in the list. If it is missing, tap **Scan for networks** or type the name.
4. Enter the password and tap **Save and connect**.

<img src="images/web-setup-en.png" alt="Setup page on the phone with a list of networks and a password field" width="320">

The radio now joins your Wi-Fi and shows the address of the web interface on the display. Write it down or look it up later in the menu under **Info**. Switch the phone back to your own Wi-Fi.

If it does not work, the display says so. The Wi-Fi of the radio stays open and you can correct the details on the setup page.

**If your router only admits known devices:** allow the MAC address of the radio there first. It is shown on the display during the setup and on the setup page.

**What you should know:** the Wi-Fi of the radio is open, so your password travels unencrypted over the air during the setup. This only concerns the moment of the setup. Do it where nobody is listening in, or use a guest network.

## Pair a speaker

1. Put the speaker or the headphones into pairing mode. How that works is described in the manual of the device.
2. Open the menu on the radio with both buttons, move to **Find Bluetooth device** with the lower button and select it with the upper button.
3. The search takes about ten seconds. Then the list of the devices found appears.
4. Move to your device with the lower button and select it with the upper button.

![List of the devices found](images/display-devices-en.png)

The radio remembers the device and connects to it by itself after every start. Measured with the devices tested, this usually takes six to seven seconds after switching on. The search is also available in the web interface.

About a second after the connection is up, the first station starts. The volume is 8 of 20 at first. How to continue is described in the [User guide](USER-GUIDE.md).

[Back to top](#installation) | [Documentation](../README.md#documentation) | [User guide](USER-GUIDE.md) | [Troubleshooting](TROUBLESHOOTING.md)

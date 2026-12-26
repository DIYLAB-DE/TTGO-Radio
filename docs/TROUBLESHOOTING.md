# Troubleshooting

**Language / Sprache: English | [Deutsch](TROUBLESHOOTING.de.md)**

[TTGO-Radio](../README.md) > [Documentation](../README.md#documentation) > Troubleshooting

[Installing](#installing) | [Messages on the display](#messages-on-the-display) | [Wi-Fi](#wi-fi) | [Bluetooth](#bluetooth) | [Sound](#sound) | [Web interface](#web-interface) | [Common questions](#common-questions) | [Still stuck](#still-stuck)

## Installing

| What you see | Cause and remedy |
|---|---|
| The board is missing from the list of the browser, or `esptool` does not find a port | Often the cable only carries power, try another one. If the board is missing even with a good cable, install the driver for its USB converter, CH9102 or CP2104 depending on the age of the board |
| On Linux the board never answers, or `esptool` reports `Permission denied` | Your user account may not access the port. On many distributions this helps: `sudo usermod -aG dialout $USER`, then log in again. A browser from Flatpak or Snap can be blocked in addition, use one from the packages of the distribution in that case |
| **The board does not answer**, `esptool` reports `Failed to connect` | Close other programs that use the port. If that does not help, hold down the button on GPIO0, press the small reset button briefly and try again. Do not release the button until the board has been found. In the normal position of the picture GPIO0 is the lower button |
| The transfer breaks off | Use another cable or USB port. In the web flasher, click **Try again**, the next attempt is slower by itself and takes about two minutes. With `esptool`, leave out `--baud 921600` |
| The display stays dark after the installation or the board keeps restarting | Press the reset button briefly. If that does not help, repeat the installation. With `esptool`, first check with `esptool flash-id` whether the board has 16 MB of flash, and mind the address `0x0` for the [first installation](INSTALLATION.md#first-installation) |
| Nothing works after an update with `esptool` | The update file belongs at the address `0x20000`. If it was written elsewhere, only the first installation helps, which deletes the stored data |

### Messages in the web flasher

| Message | What to do |
|---|---|
| **This browser cannot access the board** | Open the page on a computer in a current version of Chrome, Edge or Firefox |
| **No port was chosen** | The window of the browser was closed without a choice. Click **Try again** and choose the port |
| **This board has 4 MB of flash** | TTGO-Radio does not fit on this board, it needs the version with 16 MB |
| **This board has an ...** | This is another model. TTGO-Radio only runs on the T-Display with the plain ESP32 |
| **The connection to the board is gone** | Plug the cable back in and repeat the installation |
| **The firmware could not be loaded completely**, **The loaded firmware is damaged** | Check the internet connection, reload the page and try again. Nothing was written to the board |
| **The board does not hold what was written** | Try again, preferably with another cable. If the message keeps coming back, the flash of the board may be faulty |

For an unexpected error, the log at the bottom of the page helps. It contains the MAC address of the board, so remove that before you publish it.

## Messages on the display

The text is at the bottom left of the main view.

| Message | Meaning | What to do |
|---|---|---|
| **Wi-Fi not set up** | no network is stored | set up the Wi-Fi, see [Installation](INSTALLATION.md#set-up-the-wi-fi) |
| **Connecting to Wi-Fi...** | the radio is looking for the stored network and tries again every few seconds | if it stays that way, see [Wi-Fi](#wi-fi) |
| **No Bluetooth device** | no speaker has been chosen yet | choose **Find Bluetooth device** in the menu |
| **Waiting for ...** | the named device is not connected | switch the device on and bring it closer, see [Bluetooth](#bluetooth) |
| **Connecting...**, **Loading...** | the station is being opened | wait for a moment |
| **Stopped** | you have stopped playback | choose **Start playback** in the menu |
| **Station sends no MP3** | the station uses another format, usually AAC | look for an MP3 address of the station |
| **Station not found** | the name of the server is unknown | check the address of the station. If all stations are affected, the internet connection is missing |
| **Station unreachable** | the server does not answer | try later or check the address |
| **Station reports an error** | the server answers but does not deliver the stream | the address is often outdated, look for the current one |
| **Station sends nothing** | the connection is up but no data arrives | try later |
| **Connection lost** | the station has ended the connection | the radio connects again by itself |
| **Invalid address** | the address is wrong or redirects too often | correct the address in the [web interface](WEB-INTERFACE.md#editing-and-adding) |
| **Not enough memory** | there was not enough memory for the start | the radio tries again by itself. If it stays that way, change the station or restart the radio |

After an error the radio waits for half a second to 15 seconds before the next attempt. Only with a station that sends no MP3 does it wait for an hour, because trying again changes nothing.

## Wi-Fi

**My network is not in the list.** The ESP32 only receives Wi-Fi at 2.4 GHz. If only 5 GHz is switched on at your router, the radio does not find the network. You can also type in the name of a hidden network by hand.

**The connection fails although the password is right.** Upper and lower case count, including in the name. If your router only admits known devices, allow the MAC address of the radio there. It is shown during the setup and under **Info**. Networks that ask for a user name as well as a password, as many companies and universities use them, are not supported.

**I cannot open the page `http://192.168.4.1`.** Check whether the phone is still connected to the Wi-Fi **TTGO-Radio**. Some phones leave a Wi-Fi without internet by themselves. In that case switch off mobile data for the setup. The address begins with `http://`, not with `https://`. No more than two devices can use the Wi-Fi of the radio at the same time.

**The network at my place has changed.** Choose **Set up Wi-Fi** in the menu, see [User guide](USER-GUIDE.md#moving-to-another-wi-fi).

## Bluetooth

**My speaker does not appear in the search.** It has to be in pairing mode, switching it on is not enough. If it is connected to a phone, it is often invisible to others, so disconnect it there first. The list holds up to eight devices.

**It is found but does not connect.** Delete the pairing on the device, choose **Forget device** in the web interface and search again. A device that asks for a PIN gets `0000` from the radio.

**After switching on, the radio stays at "Waiting for ...".** The connection normally takes six to seven seconds, sometimes around 20. Some speakers connect to the phone they were last used with first. If it takes longer than a minute, switch the speaker off and on again.

**My phone does not appear in the list.** Phones send sound, they do not accept it. The radio needs a speaker or headphones.

**The volume keys of the speaker do not change the display.** Not every device reports its volume. The radio then makes the sound quieter itself, and both controls work independently of each other.

## Sound

**The sound drops out now and then.** There are three common causes:

1. Weak Wi-Fi. If only one arc or only the dot is lit in the Wi-Fi icon, move the radio closer to the router.
2. Weak Bluetooth. Walls and people are in the way of the signal. Move the radio closer to the speaker.
3. A station with a high bitrate. Stations at 320 kbit/s do play, but gaps were counted during the measurement. A stream at 128 kbit/s of the same station is easier for the radio.

Wi-Fi and Bluetooth share one antenna on this board. Why that is so sensitive is described in [How it works](HOW-IT-WORKS.md#one-antenna-for-two-radio-systems).

**The sound breaks off every few seconds and starts again.** This is typical of a station with an `https://` address. Look for the same station under `http://`.

**The station is shown as playing but nothing can be heard.** Check whether the volume is 0, on the radio and on the speaker. If the level meter stays dark although the volume is not 0, the station may use MP3 without a fixed bitrate ("free format"), which the radio skips.

**Changing the station takes a moment.** The radio waits for 0.7 seconds to see whether you go on, then it connects and first collects a small reserve. In a test with ten stations the sound came after 0.9 to 3.0 seconds.

**The sound stops for a moment when I search for networks.** That is normal. During the search the antenna listens on other channels, the small reserve runs empty.

## Web interface

**The page does not open.** Phone and radio must be in the same Wi-Fi. A guest network is usually separated from the rest. The address may have changed, you find the current one in the menu under **Info**. Type `http://` in front of it, because some browsers try `https://` first.

**The page is slow or shows "Radio not reachable...".** The radio processes one request at a time and takes care of the sound first. Close other windows that have the page open.

**"The station list has changed in the meantime."** The list was changed at another place. Reload it and repeat your change.

**The screenshot does not work.** The radio gives up if the picture does not get through in a few seconds. Try again or move closer to the router.

## Common questions

**Can I connect a speaker by cable, an external DAC or an amplifier?** Not with this firmware. The sound goes exclusively over Bluetooth. The firmware does not use the I2S bus, so a connected DAC or I2S amplifier stays silent. The idea of the project is to manage without additional hardware.

The ESP32 itself does have I2S, so anyone who changes the firmware could add it. The [pinout in the LilyGO wiki](https://wiki.lilygo.cc/products/t-display-series/t-display/#pinout) shows GPIO 25, 26 and 27 on the pin row, among others, and this firmware does not use them (the order number shown in the wiki belongs to the 4 MB version). Nothing has been prepared or tested for this.

A possible way to an existing stereo system is a Bluetooth receiver with a cable output. For the radio it is a Bluetooth speaker like any other. This has not been tested either.

**Does it run on a battery?** It is possible, but has not been tested with this firmware yet. According to LilyGO, the board has a charging circuit and a connector with a pitch of 1.25 mm for a single-cell LiPo battery. The board charges the battery while it is connected to USB. How long the radio runs on it has not been measured, and the radio does not show a charge level.

Two things matter when choosing a battery. **Compare the polarity before you plug it in:** batteries with a fitting plug are sold with either polarity, and the wrong one can destroy the board. LilyGO's photo of the board shows no plus or minus at the connector, so measure if in doubt. **The battery has to tolerate the charging current:** by the schematic it is about 500 mA, which is too much for very small batteries.

**Can I use a T-Display with 4 MB?** No, the division of the flash needs 16 MB. The suitable order numbers are at the top of the [start page](../README.md).

**Does the radio need an account or an app?** No. It connects directly to the station you have chosen. The web interface comes from the radio itself.

**How do I reset everything?** Repeat the [first installation](INSTALLATION.md#first-installation) with `esptool` and `--erase-all`. This deletes Wi-Fi, pairing, station list and settings. The web flasher is not suitable for this, it keeps the data on a board that already has TTGO-Radio.

**How do I get the original station list back?** Delete all stations or import a list without any. The radio then restores its built-in list.

## Still stuck

Have a look at the [Limits](../README.md#limits-of-this-version) and the open issues in the [project on GitHub](https://github.com/DIYLAB-DE/TTGO-Radio/issues). For a new report the version helps (menu, **Info**), the address of the station, the model of the speaker and what is shown on the display. The log of the serial port says more, see [Development](DEVELOPMENT.md#serial-console). It is in German and contains the name of your Wi-Fi and addresses of devices, so remove those before you publish it.

[Back to top](#troubleshooting) | [Documentation](../README.md#documentation) | [Installation](INSTALLATION.md) | [User guide](USER-GUIDE.md)

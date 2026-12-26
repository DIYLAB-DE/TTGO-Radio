# Changelog

[TTGO-Radio](README.md) > Changelog

A version is named after the day of its release: `v<year>.<month>.<day>`, with a further number if there is more than one release on the same day. The finished files are under [Releases](https://github.com/DIYLAB-DE/TTGO-Radio/releases), and the [web flasher](https://diylab-de.github.io/TTGO-Radio/) always installs the latest version.

## v26.12.26

First public version. It needs a LilyGO TTGO T-Display with the ESP32 and 16 MB of flash.

### What it can do

- Internet radio in MP3 over Wi-Fi, with the sound going to a Bluetooth speaker or Bluetooth headphones. No further hardware is needed.
- 70 stored stations, ten of them as favourites. The list can be edited, sorted, exported and imported in the web interface.
- Search for Bluetooth devices, pair once, then connect automatically. If the device allows it, the radio sets the device's own volume.
- Operation with the two buttons of the board: station, volume and menu.
- Web interface for stations, Bluetooth, Wi-Fi, brightness, language and a screenshot of the display.
- Setup of the Wi-Fi with a phone, through a Wi-Fi that the radio opens itself.
- English and German on the display and in the web interface.
- Web flasher that installs the firmware from the browser and keeps the stored data during an update.

### Known limits

- Only MP3. Stations in AAC or other formats are rejected with a message, MP3 without a fixed bitrate ("free format") stays silent.
- Stations with an `https://` address drop out every few seconds. Of the 70 stored stations this affects one.
- The web interface has no password, and the Wi-Fi for the setup is open.
- The radio remembers one Bluetooth device at a time.

All limits are listed in the [README](README.md#limits-of-this-version).

[Back to top](#changelog) | [TTGO-Radio](README.md) | [Installation](docs/INSTALLATION.md)

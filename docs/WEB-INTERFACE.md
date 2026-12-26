# Web interface

**Language / Sprache: English | [Deutsch](WEB-INTERFACE.de.md)**

[TTGO-Radio](../README.md) > [Documentation](../README.md#documentation) > Web interface

[Opening](#opening) | [Playing](#playing) | [Station list](#station-list) | [Export and import](#export-and-import) | [Bluetooth](#bluetooth) | [Display and screenshot](#display-and-screenshot) | [Wi-Fi](#wi-fi) | [Security](#security)

## Opening

Phone or computer must be in the same Wi-Fi as the radio. The address is shown on the radio in the menu under **Info**, for example `http://192.168.1.57`. Enter it in the browser with `http://` in front. Many routers also list the radio under the name `ttgo-radio`.

![Web interface in a wide window](images/web-desktop-en.png)

The selector at the top switches the language, on the display of the radio at the same time. Next to it you see the Wi-Fi and the Bluetooth device, both green when the connection is up.

## Playing

The section **Now playing** shows the station, the title of the song and the bitrate. The arrows go to the previous and the next station, **Stop** and **Start** stop and start playback, the slider sets the volume from 0 to 20.

You can also start a station directly from the list with the triangle in front of its name.

## Station list

The list has 70 fixed positions. The radio skips empty positions when you change the station. When the radio is new, all 70 are taken, and ten of them are favourites.

<img src="images/web-phone-en.png" alt="Web interface on the phone with the station list" width="320">

### Searching and favourites

- The search field finds stations by name and short name.
- **All stations** and **Favourites** narrow down the list. At the same time they determine which stations the buttons on the radio go through. It is the same setting as in the menu.
- A tap on the star marks a station as a favourite or removes the mark. This is stored immediately. As long as there are no favourites, the buttons go through all stations.

### Editing and adding

The pencil opens a station. **+ Station** below the list creates a new one on the first free position. If all are taken, delete a station first.

<img src="images/web-edit-en.png" alt="Form for a station with short name, name and address" width="380">

- The **short name** is shown in large letters on the display of the radio, the **name** in the web interface.
- The **address** begins with `http://` or `https://`. Direct addresses of an MP3 stream and playlists (`.m3u`, `.pls`) are possible.
- The number at the right shows how much of the available length is used. Letters with an accent and other special characters count more than once.

Use an address with `http://` whenever there is one. The page accepts `https://` as well, but the sound of these stations breaks off every few seconds, see [How it works](HOW-IT-WORKS.md#why-https-and-aac-do-not-work). The radio only plays MP3. Many stations that send AAC also offer an MP3 stream, its address is usually given on the website of the station.

### Sorting

**Sort** opens the list for moving stations. Choose a position, choose the new position and press **Move**. On a computer you can also drag the stations with the mouse. The others move along. Nothing is stored until you press **Save**.

<img src="images/web-sort-en.png" alt="Sorting the station list" width="320">

### What happens to playback

Changes to the list do not stop the station that is playing. Only if you delete it, or if it is missing in an imported list, does the radio change to another one. A new address for the current station takes effect the next time it starts. If the station is not playing at that moment, it takes effect immediately.

If you save a list without any station, the radio restores its built-in list.

If the list was changed elsewhere in the meantime, for example on a second phone, the page tells you and offers to reload it. This prevents one change from overwriting the other.

## Export and import

**Export** saves the whole list as a file, with a name such as `ttgo-sender_2026-12-26.json`. This is your backup before a complete new installation.

**Import** reads such a file. Before anything is stored, the page shows how many stations and favourites the file contains and how many positions would change:

<img src="images/web-import-en.png" alt="Preview of an imported list" width="380">

**Save** replaces the whole list, **Cancel** leaves everything as it was. A faulty file is rejected without changing anything. The file may be 64 KB in size at most.

If the list contains more than ten favourites, a note appears during the export: other radios with the same file format accept ten at most. This radio itself has no such limit.

## Bluetooth

<img src="images/web-bluetooth-en.png" alt="Section Bluetooth with the devices found" width="380">

**Find devices** searches for speakers and headphones for ten seconds. Put your device into pairing mode beforehand. **Connect** selects a device found, the radio remembers it. **Forget device** deletes the stored device, after that the radio does not connect to anything until you choose a new one.

The number behind the name is the signal strength. The closer it is to zero, the better the reception.

## Display and screenshot

<img src="images/web-display-en.png" alt="Sections Display and System" width="380">

**Brightness** can be set from 5 to 100 percent. The slider alone does not change anything yet, only **Save** switches the display. Below the slider you see the value currently in use on the radio.

**Download PNG** saves the current picture of the radio as `ttgo-radio.png`. This takes about two seconds. During that time the display stands still, the music continues and the buttons respond. With poor Wi-Fi reception the radio gives up after a few seconds, then simply try again.

> The picture shows everything that is on the display at that moment. Under **Info** this includes the name of your Wi-Fi and the MAC address of the radio. Think of that before you share such a picture.

The section **System** shows the version, the MAC address and the running time. **Rotate display** turns the picture by 180 degrees, **Restart** starts the radio again.

## Wi-Fi

**Change Wi-Fi** in the section **System** opens the setup right below it. Search for a network or type its name, enter the password and press **Save and connect**. **Cancel** closes the setup without changing anything. The search briefly interrupts the sound during playback.

The radio switches to the new Wi-Fi immediately. The address of the web interface changes with it, you find the new one on the radio under **Info**.

If the password was wrong, the radio does not return to the previous Wi-Fi by itself. In that case choose **Set up Wi-Fi** in the menu of the radio, see [User guide](USER-GUIDE.md#moving-to-another-wi-fi).

## Security

The web interface has no password. Anyone in the same Wi-Fi can operate the radio, change the station list and set another Wi-Fi. The connection is not encrypted.

- Run the radio only in a network whose users you trust.
- Do not make it reachable from the internet, so no port forwarding in the router.

The radio rejects changes sent by a foreign website in your browser. This does not protect against people or programs in your own network.

[Back to top](#web-interface) | [Documentation](../README.md#documentation) | [User guide](USER-GUIDE.md) | [Troubleshooting](TROUBLESHOOTING.md)

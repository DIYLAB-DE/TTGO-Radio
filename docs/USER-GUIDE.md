# User guide

**Language / Sprache: English | [Deutsch](USER-GUIDE.de.md)**

[TTGO-Radio](../README.md) > [Documentation](../README.md#documentation) > User guide

[Buttons](#buttons) | [Main view](#main-view) | [Volume](#volume) | [Menu](#menu) | [Changing the speaker](#changing-the-speaker) | [Moving to another Wi-Fi](#moving-to-another-wi-fi)

## Buttons

| Button | In the main view | In the menu |
|---|---|---|
| upper, press briefly | next station | select the marked entry |
| lower, press briefly | previous station | move to the next entry |
| upper, hold | volume up | back |
| lower, hold | volume down | back |
| both together | open the menu | close the menu |

The icons at the edge of the picture next to the buttons show what each button does at the moment.

You can step through several stations quickly one after the other. The radio only starts the one you stop at for a moment.

If you turn the picture in the menu, the buttons swap roles with it: the upper one is always the one that is on top at that moment.

## Main view

![Main view while playing](images/display-main-en.png)

At the top are the Wi-Fi icon, the Bluetooth icon with the name of the connected device, and the volume. In the middle is the short name of the station, above it its position in the list, below it the title of the current song if the station sends it. At the bottom left is the state or the bitrate of the station, at the bottom right the level meter.

### Wi-Fi icon

The icon at the top left shows how good the reception is. With strong reception the dot and all three arcs light up. As the reception gets weaker, the arcs go dark from the outside in, and with very weak reception only the dot is left. If the sound drops out then, a place closer to the router helps.

| Colour | Meaning |
|---|---|
| green | connected |
| orange | the radio is connecting |
| grey | no Wi-Fi |

### Playback state

The small icon on the right below the top line shows what the radio is doing. It is only a display. You stop and start playback in the menu or in the web interface.

| Icon | Meaning |
|---|---|
| green triangle | the station is playing |
| orange circular arrows | the radio is connecting to the Wi-Fi, the Bluetooth device or the station, or it is still loading |
| red warning triangle | there is a problem with the station, the radio tries again by itself after a few seconds. If **Station sends no MP3** is shown at the bottom, only another station helps |
| grey square | nothing is playing: playback is stopped, no Wi-Fi is set up, the setup is running or no Bluetooth device has been chosen |

At the bottom left there is a short text to go with it, for example **Stopped** or **Station not found**. What the messages mean is described under [Troubleshooting](TROUBLESHOOTING.md#messages-on-the-display).

![Main view while the radio waits for the speaker](images/display-waiting-en.png)

### Level meter

During playback, two rows of small bars at the bottom right show how loud the station is at the moment, the upper row for left, the lower one for right. Quiet passages light up green, loud ones yellow, very loud ones red. Red is not a fault, many music stations are this loud all the time.

The meter follows the sound of the station, not the volume you have set. Only at volume 0 does it stay dark. With a mono station both rows move alike.

## Volume

![Volume view](images/display-volume-en.png)

Hold a button and the volume changes step by step. The volume view stays for almost two seconds. As long as it is visible, a short press changes the volume by one step as well. There are 20 steps, 0 is silent.

If the speaker or the headphones allow it, the radio sets the volume of the device itself. The sound then travels at full level, and the device makes it quieter. If you change the volume on the device, the display of the radio follows. With other devices the radio makes the sound quieter itself, and the control on the device works independently of it.

## Menu

![Menu](images/display-menu-en.png)

| Entry | Effect |
|---|---|
| **Stop playback** / **Start playback** | stops the station or starts it again |
| **Stations: all** / **Stations: favourites** | determines whether the buttons go through all stations or only the favourites. The current station keeps playing |
| **Find Bluetooth device** | searches for speakers and headphones, the devices found appear as a list |
| **Set up Wi-Fi** | opens the radio's own Wi-Fi for the setup |
| **Rotate display** | turns the picture by 180 degrees |
| **Language: English** | switches between English and German. When the radio is set to German, the entry reads **Sprache: Deutsch** |
| **Info** | shows Wi-Fi, address of the web interface, MAC address, Bluetooth device, running time and version |
| **Back** | closes the menu |

Without any input the menu closes after 20 seconds.

![Info page](images/display-info-en.png)

Station, volume, language, rotation and brightness are kept when the radio is switched off. New values are stored after about three seconds, so do not pull the plug right after a change. After switching on, the radio plays the last station again, even if you had stopped playback before.

## Changing the speaker

The radio remembers one device. To use another one, put it into pairing mode, choose **Find Bluetooth device** in the menu and select it. From then on the radio connects to the new device.

If the device is switched off when the radio starts, the display shows **Waiting for ...** with its name. As soon as the device is on, the two find each other. In five tests with one speaker the sound was back after 4 to 17 seconds.

The keys on the speaker or on the headphones for next, previous and pause control the radio, provided the device sends them.

## Moving to another Wi-Fi

Choose **Set up Wi-Fi** in the menu. The radio opens its own Wi-Fi, and the setup works as it did the first time, see [Installation](INSTALLATION.md#set-up-the-wi-fi). If you change your mind, press the lower button briefly, the radio then returns to the previous Wi-Fi.

If the previous Wi-Fi cannot be reached, the radio shows **Connecting to Wi-Fi...** and keeps trying until you set up a new one.

As long as the radio is still in the old Wi-Fi, the change is also possible in the [web interface](WEB-INTERFACE.md#wi-fi).

[Back to top](#user-guide) | [Documentation](../README.md#documentation) | [Web interface](WEB-INTERFACE.md) | [Troubleshooting](TROUBLESHOOTING.md)

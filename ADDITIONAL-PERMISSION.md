# Additional permissions for the Helix MP3 decoder and the ESP-IDF binary libraries

TTGO-Radio

Copyright (C) 2026 DIYLAB-DE

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 3 of the License.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY, without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with this program, see the file [LICENSE](LICENSE). If not, see <https://www.gnu.org/licenses/>.

## Additional permissions under GNU GPL version 3 section 7

### 1. Helix MP3 decoder

If you modify this Program, or any covered work, by linking or combining it with the Helix MP3 decoder (or a modified version of that library), containing parts covered by the terms of the RealNetworks Public Source License (RPSL) or the RealNetworks Community Source License (RCSL), the licensors of this Program grant you additional permission to convey the resulting work. Corresponding Source for a non-source form of such a combination shall include the source code for the parts of the Helix MP3 decoder used as well as that of the covered work.

### 2. ESP-IDF binary libraries

If you modify this Program, or any covered work, by linking or combining it with the ESP-IDF binary libraries (or modified versions of those libraries), containing parts covered by the terms of the Apache License, Version 2.0, or the MIT License, the licensors of this Program grant you additional permission to convey the resulting work. Corresponding Source for a non-source form of such a combination does not have to include source code for the ESP-IDF binary libraries, because ESP-IDF supplies them only as binary files.

### Using both permissions together

Both permissions may be used for the same work. The source code for the parts of the Helix MP3 decoder used then remains part of the Corresponding Source, source code for the ESP-IDF binary libraries does not have to be included.

## Terms used

- "This Program" is TTGO-Radio. This includes its files without a notice of their own, for example the generated files `main/fonts.c` and `main/fonts.h`. Third-party parts keep their own licences, see [Licences and origin](docs/LICENSES.md).
- "Helix MP3 decoder" is the fixed-point MP3 decoder by RealNetworks. TTGO-Radio uses it through the component [chmorgan/esp-libhelix-mp3](https://components.espressif.com/components/chmorgan/esp-libhelix-mp3).
- "ESP-IDF binary libraries" are the following libraries for the ESP32, which [ESP-IDF](https://github.com/espressif/esp-idf) 5.5 supplies only as binary files:
  - the radio libraries by Espressif for Wi-Fi, Bluetooth and the radio hardware, licensed under the Apache License, Version 2.0: `libbtdm_app.a`, `libcoexist.a`, `libcore.a`, `libespnow.a`, `libmesh.a`, `libnet80211.a`, `libphy.a`, `libpp.a` and `librtc.a`
  - the processor library Xtensa HAL by Tensilica Inc. and Cadence Design Systems, Inc., licensed under the MIT License: `libxt_hal.a`

The permissions cover no other libraries. They do not change the licences of the decoder and of the ESP-IDF binary libraries.

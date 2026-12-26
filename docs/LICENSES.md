# Licences and origin

**Language / Sprache: English | [Deutsch](LICENSES.de.md)**

[TTGO-Radio](../README.md) > [Documentation](../README.md#documentation) > Licences and origin

[Source code and libraries](#source-code-and-libraries) | [Fonts and icons](#fonts-and-icons) | [Note on the MP3 decoder](#note-on-the-mp3-decoder) | [Note on the binary libraries](#note-on-the-binary-libraries)

The source code of TTGO-Radio is licensed under the **GNU GPL version 3**, see the [full text of the licence](../LICENSE). Third-party parts that are included or loaded when building keep their copyright notices and their own licences. This overview assigns the parts to the enclosed texts.

## Source code and libraries

| Part | Origin and licence | Enclosed text |
| --- | --- | --- |
| TTGO-Radio | DIYLAB-DE, GPL-3.0 with additional permissions for the Helix MP3 decoder and the binary libraries from ESP-IDF | [GPLv3](../LICENSE), [additional permissions](../ADDITIONAL-PERMISSION.md) |
| Helix MP3 decoder | RealNetworks, RPSL/RCSL. Is loaded as the component [chmorgan/esp-libhelix-mp3](https://components.espressif.com/components/chmorgan/esp-libhelix-mp3) when building and is not in the repository | [Helix notice](licenses/Helix-LICENSE.txt), [RPSL](licenses/Helix-RPSL.txt), [RCSL](licenses/Helix-RCSL.txt) |
| Component esp-libhelix-mp3 | Chris Morgan, Apache-2.0 for the integration into ESP-IDF | [Apache-2.0](licenses/Apache-2.0.txt) |
| ESP-IDF 5.5 | Espressif and contributors, mostly Apache-2.0, observe the notices of the individual components. The radio libraries for Wi-Fi and Bluetooth are only available as binary files from Espressif | [Apache-2.0](licenses/Apache-2.0.txt), [ESP-IDF](https://github.com/espressif/esp-idf) |
| Xtensa HAL | Copyright 2003, 2006, 2010 Tensilica Inc., Copyright 1999-2015 Cadence Design Systems, Inc., MIT. Processor library `libxt_hal.a`, only available as a binary file in ESP-IDF | [MIT](licenses/Xtensa-HAL-LICENSE.txt) |
| esptool-js 0.7.1 | Copyright 2019 Espressif Systems (Shanghai) CO LTD, [espressif/esptool-js](https://github.com/espressif/esptool-js), Apache-2.0. Transfers the firmware in the web flasher and is included unchanged in `webflasher/esptool-js/` | [Apache-2.0](licenses/Apache-2.0.txt) |
| pako 2.1.0 | Copyright 2014-2017 Vitaly Puzrin and Andrei Tuputcyn, Copyright 1995-2013 Jean-loup Gailly and Mark Adler, [nodeca/pako](https://github.com/nodeca/pako), MIT and Zlib. Contained in esptool-js | [MIT](licenses/pako-LICENSE.txt), [Zlib](licenses/pako-zlib-LICENSE.txt) |

## Fonts and icons

The fonts are included as bitmaps in `main/fonts.c`, created with `tools/mkfont.py`.

| Part | Origin and licence | Enclosed text |
| --- | --- | --- |
| Inter and Inter Display | Copyright 2016-2023 The Inter Project Authors, [rsms/inter](https://github.com/rsms/inter), SIL OFL 1.1 | [OFL 1.1](licenses/OFL-1.1.txt) |
| Icons from Font Awesome 4 | Copyright 2012-2018 Dave Gandy, [FortAwesome/Font-Awesome](https://github.com/FortAwesome/Font-Awesome), font file under SIL OFL 1.1 | [OFL 1.1](licenses/OFL-1.1.txt) |

## Note on the MP3 decoder

The Free Software Foundation lists the RPSL as a free licence that is not compatible with the GPL. TTGO-Radio therefore supplements the GPL-3.0 with an [additional permission](../ADDITIONAL-PERMISSION.md) under section 7. It allows passing on TTGO-Radio combined with the Helix MP3 decoder, for example as finished firmware, also with a modified version of the decoder.

The decoder remains a separate part under its own licence, whose conditions still have to be met. Its source code is in the component that is loaded when building, the version is in `dependencies.lock`.

## Note on the binary libraries

The firmware contains libraries that ESP-IDF supplies only as binary files, without source code. These are Espressif's radio libraries for Wi-Fi, Bluetooth and the radio hardware, licensed under the Apache-2.0, and the processor library Xtensa HAL by Tensilica and Cadence, licensed under the MIT License. A second [additional permission](../ADDITIONAL-PERMISSION.md) therefore allows passing on TTGO-Radio combined with these libraries, without their source code having to be included. The file lists the libraries by name.

The two permissions cover no other libraries. The English wording in that file is authoritative.

[Back to top](#licences-and-origin) | [Documentation](../README.md#documentation) | [Development](DEVELOPMENT.md)

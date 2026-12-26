# Lizenzen und Herkunft

**Language / Sprache: [English](LICENSES.md) | Deutsch**

[TTGO-Radio](../README.de.md) > [Dokumentation](../README.de.md#dokumentation) > Lizenzen und Herkunft

[Quellcode und Bibliotheken](#quellcode-und-bibliotheken) | [Schriften und Symbole](#schriften-und-symbole) | [Hinweis zum MP3-Dekoder](#hinweis-zum-mp3-dekoder) | [Hinweis zu den Binärbibliotheken](#hinweis-zu-den-binärbibliotheken)

Der Quellcode von TTGO-Radio steht unter der **GNU GPL Version 3**, siehe [vollständigen Lizenztext](../LICENSE). Enthaltene und beim Bauen hinzugeladene Fremdanteile behalten ihre Urhebervermerke und ihre jeweiligen Lizenzen. Diese Übersicht ordnet die Bestandteile den beigefügten Texten zu.

## Quellcode und Bibliotheken

| Bestandteil | Herkunft und Lizenz | Beilage |
| --- | --- | --- |
| TTGO-Radio | DIYLAB-DE, GPL-3.0 mit zusätzlichen Erlaubnissen für den Helix-MP3-Dekoder und die Binärbibliotheken aus ESP-IDF | [GPLv3](../LICENSE), [zusätzliche Erlaubnisse](../ADDITIONAL-PERMISSION.md) |
| Helix-MP3-Dekoder | RealNetworks, RPSL/RCSL. Wird beim Bauen als Komponente [chmorgan/esp-libhelix-mp3](https://components.espressif.com/components/chmorgan/esp-libhelix-mp3) geladen und liegt nicht im Repository | [Helix-Hinweis](licenses/Helix-LICENSE.txt), [RPSL](licenses/Helix-RPSL.txt), [RCSL](licenses/Helix-RCSL.txt) |
| Komponente esp-libhelix-mp3 | Chris Morgan, Apache-2.0 für die Einbindung in ESP-IDF | [Apache-2.0](licenses/Apache-2.0.txt) |
| ESP-IDF 5.5 | Espressif und Mitwirkende, überwiegend Apache-2.0, jeweilige Komponentenvermerke beachten. Die Funkbibliotheken für WLAN und Bluetooth liegen nur als Binärdateien von Espressif vor | [Apache-2.0](licenses/Apache-2.0.txt), [ESP-IDF](https://github.com/espressif/esp-idf) |
| Xtensa HAL | Copyright 2003, 2006, 2010 Tensilica Inc., Copyright 1999-2015 Cadence Design Systems, Inc., MIT. Prozessorbibliothek `libxt_hal.a`, liegt in ESP-IDF nur als Binärdatei vor | [MIT](licenses/Xtensa-HAL-LICENSE.txt) |
| esptool-js 0.7.1 | Copyright 2019 Espressif Systems (Shanghai) CO LTD, [espressif/esptool-js](https://github.com/espressif/esptool-js), Apache-2.0. Überträgt im Web-Flasher die Firmware und liegt unverändert in `webflasher/esptool-js/` | [Apache-2.0](licenses/Apache-2.0.txt) |
| pako 2.1.0 | Copyright 2014-2017 Vitaly Puzrin und Andrei Tuputcyn, Copyright 1995-2013 Jean-loup Gailly und Mark Adler, [nodeca/pako](https://github.com/nodeca/pako), MIT und Zlib. In esptool-js enthalten | [MIT](licenses/pako-LICENSE.txt), [Zlib](licenses/pako-zlib-LICENSE.txt) |

## Schriften und Symbole

Die Schriften sind als Bitmaps in `main/fonts.c` enthalten, erzeugt mit `tools/mkfont.py`.

| Bestandteil | Herkunft und Lizenz | Beilage |
| --- | --- | --- |
| Inter und Inter Display | Copyright 2016-2023 The Inter Project Authors, [rsms/inter](https://github.com/rsms/inter), SIL OFL 1.1 | [OFL 1.1](licenses/OFL-1.1.txt) |
| Symbole aus Font Awesome 4 | Copyright 2012-2018 Dave Gandy, [FortAwesome/Font-Awesome](https://github.com/FortAwesome/Font-Awesome), Schriftdatei unter SIL OFL 1.1 | [OFL 1.1](licenses/OFL-1.1.txt) |

## Hinweis zum MP3-Dekoder

Die Free Software Foundation führt die RPSL als freie Lizenz, die sich nicht mit der GPL verträgt. TTGO-Radio ergänzt die GPL-3.0 deshalb nach Abschnitt 7 um eine [zusätzliche Erlaubnis](../ADDITIONAL-PERMISSION.md). Sie lässt zu, TTGO-Radio zusammen mit dem Helix-MP3-Dekoder weiterzugeben, zum Beispiel als fertige Firmware, auch mit einer veränderten Fassung des Dekoders.

Der Dekoder bleibt ein eigenständiger Bestandteil unter seiner eigenen Lizenz, deren Bedingungen weiterhin einzuhalten sind. Sein Quellcode steckt in der Komponente, die beim Bauen geladen wird, die Version steht in `dependencies.lock`.

## Hinweis zu den Binärbibliotheken

Die Firmware enthält Bibliotheken, die ESP-IDF nur als Binärdateien ohne Quellcode liefert. Das sind die Funkbibliotheken von Espressif für WLAN, Bluetooth und die Funkhardware unter der Apache-2.0 und die Prozessorbibliothek Xtensa HAL von Tensilica und Cadence unter der MIT-Lizenz. Eine zweite [zusätzliche Erlaubnis](../ADDITIONAL-PERMISSION.md) lässt deshalb zu, TTGO-Radio zusammen mit diesen Bibliotheken weiterzugeben, ohne dass deren Quellcode beiliegen muss. Die Datei nennt die Bibliotheken einzeln.

Für andere Bibliotheken gelten die beiden Erlaubnisse nicht. Maßgeblich ist der englische Wortlaut in dieser Datei.

[Nach oben](#lizenzen-und-herkunft) | [Dokumentation](../README.de.md#dokumentation) | [Entwicklung](DEVELOPMENT.de.md)

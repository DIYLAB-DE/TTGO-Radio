# Entwicklung

**Language / Sprache: [English](DEVELOPMENT.md) | Deutsch**

[TTGO-Radio](../README.de.md) > [Dokumentation](../README.de.md#dokumentation) > Entwicklung

[Voraussetzungen](#voraussetzungen) | [Bauen und Flashen](#bauen-und-flashen) | [Aufbau](#aufbau) | [Werkzeuge](#werkzeuge) | [Serielle Konsole](#serielle-konsole) | [Schnittstelle](#schnittstelle-der-weboberfläche) | [Senderliste](#senderliste) | [Bildschirmfoto](#bildschirmfoto) | [Formatierung](#formatierung)

Diese Seite ist für alle, die die Firmware bauen oder ändern wollen. Warum die Teile so angeordnet sind, steht unter [Funktionsprinzip](HOW-IT-WORKS.de.md).

> Alle Kommentare im Code sind englisch. Das Log, die serielle Konsole und die Ausgaben der Werkzeuge sind deutsch.

## Voraussetzungen

- **ESP-IDF 5.5.x**, am besten installiert mit dem [Espressif Installation Manager](https://github.com/espressif/idf-im-ui) (EIM). `tools/idf.sh` aktiviert die neueste dort installierte Version 5.5. Bei einer anderen Art der Installation aktivierst Du vorher deren Umgebung (`. ./export.sh` im Ordner des IDF), `tools/idf.sh` benutzt sie dann. Andere Versionen des IDF werden beim Bauen abgelehnt.
- **Für die Werkzeuge:** Python 3 mit `pyserial` (serieller Mitschnitt) und `Pillow` (Vorschaubilder, Schriften), dazu `gcc` mit `libasan` und `libubsan` für die Prüfungen am PC. Bei manchen Distributionen sind diese beiden eigene Pakete.
- **Unter Linux** muss das Benutzerkonto in der Gruppe `dialout` sein, damit der serielle Port ohne `sudo` erreichbar ist. Der Name der Gruppe hängt von der Distribution ab.

Der MP3-Dekoder wird beim ersten Bauen als Komponente nach `managed_components/` geladen. Dafür braucht der Rechner einmal Internet.

Die Skripte in `tools/` sind für Linux geschrieben und nur dort benutzt worden. Unter Windows und macOS kannst Du in der aktivierten Umgebung des IDF direkt `idf.py` aufrufen.

## Bauen und Flashen

```bash
tools/idf.sh build
```

```bash
tools/idf.sh -p /dev/ttyACM0 -b 921600 flash
```

`tools/idf.sh` reicht alle Argumente an `idf.py` weiter. Hängen mehrere Boards am Rechner, trifft ein Pfad unter `/dev/serial/by-id/` ein bestimmtes. Boards mit dem USB-Wandler CH9102 stehen dort als `usb-1a86_USB_Single_Serial_*`, ältere Boards haben einen anderen Wandler.

Nach Änderungen an `sdkconfig.defaults` vorher die Datei `sdkconfig` löschen, sonst gelten die alten Werte weiter.

Der Flash ist vollständig aufgeteilt (`partitions.csv`):

| Bereich | Adresse | Größe | Inhalt |
|---|---|---|---|
| Bootloader | `0x1000` | bis 28 KB | startet das Programm |
| Partitionstabelle | `0x8000` | 4 KB | die hier gezeigte Aufteilung |
| `nvs` | `0x9000` | 92 KB | WLAN, Kopplung, Einstellungen |
| `factory` | `0x20000` | 15,8125 MB | das Programm, derzeit rund 1,6 MB |
| `stations` | `0xFF0000` | 64 KB | Senderliste, zwei Plätze zu je 32 KB |

`flash` schreibt Bootloader, Partitionstabelle und Programm. Die Bereiche `nvs` und `stations` bleiben, wie sie sind.

## Aufbau

| Datei | Aufgabe |
|---|---|
| `main/main.c` | Startreihenfolge |
| `main/app.c` | Steuerung: Taster, Ansichten, Regeln für die Wiedergabe |
| `main/radio.c` | Pipeline: Stream, Puffer, Dekoder, Ton für Bluetooth |
| `main/stream.c` | HTTP- und ICY-Client (läuft auch am PC) |
| `main/decoder.c` | Helix-MP3-Dekoder, Lautstärke, Abtastratenwandler (läuft auch am PC) |
| `main/bt_audio.c` | A2DP-Quelle, Gerätesuche, AVRCP-Tasten, Lautstärke des Geräts |
| `main/net.c` | WLAN als Station, Einrichtung über einen Zugangspunkt |
| `main/web.c`, `main/www/index.html` | Weboberfläche und ihre Schnittstelle |
| `main/ui_draw.c`, `main/gfx.c`, `main/fonts.c` | Layouts, Textausgabe, Schriften (laufen auch am PC) |
| `main/lcd.c` | Display-Treiber (ST7789 über SPI), liest für das Bildschirmfoto auch zurück |
| `main/I18n.c`, `main/Strings_*.c` | Texte in Deutsch und Englisch |
| `main/settings.c` | gespeicherte Werte und Senderliste |
| `main/console.c` | Diagnose über die serielle Schnittstelle |
| `main/board.h` | Pins, Name und Version |
| `webflasher/` | Webseite, die die Firmware aus dem Browser aufspielt, siehe [Web-Flasher](#web-flasher) |

Alle Bedienwege (Taster, Weboberfläche, Konsole, Tasten am Lautsprecher) schicken Ereignisse an die Steuerung in `app.c`. Nur deren Task ändert den Zustand.

Der Weg des Tons: `radio.c` holt den Stream in einem Task und füllt einen Puffer für MP3-Daten. Ein zweiter Task dekodiert daraus, rechnet auf 44,1 kHz Stereo um und füllt einen kleinen Puffer für den Ton. Der Bluetooth-Stack holt sich den Ton im eigenen Takt über `radio_pcm_read()` ab. Diese Funktion darf nie blockieren.

### Texte und Sprachen

Jeder Text, den ein Anwender sieht, steht in einem der Module `Strings_<modul>.h/.c`, mit Schlüssel, deutschem und englischem Wortlaut. Im Code wird er über `STR(key)` oder `STRF(buf, key, ...)` geholt. Jeder Schlüssel trägt im oberen Byte die Kennung seines Moduls, deshalb genügt ein einziges `STR()` für alle Module.

Die Weboberfläche führt ihr eigenes Wörterbuch `I18N` in `index.html` mit `t()` und `tf()`.

`tools/uisim/run.sh` prüft bei jedem Lauf, ob alle Display-Texte in beiden Sprachen in ihr Feld passen und ob die Platzhalter übereinstimmen.

### Arbeitsspeicher

Ohne PSRAM ist der Arbeitsspeicher der Engpass. Die wichtigsten Stellschrauben stehen kommentiert in `sdkconfig.defaults` (kein Bluetooth Low Energy, kleine WLAN-Puffer, Bluetooth-Speicher erst bei Bedarf) und in `main/radio.c` (Größen der Puffer). Selten gebrauchte Texte und Listen liegen mit `RTC_SLOW_ATTR` im langsamen RTC-Speicher, der fast voll ist. Gemessene Werte stehen unter [Funktionsprinzip](HOW-IT-WORKS.de.md#messwerte).

Wer hier etwas ändert, vergleicht am besten vorher und nachher die Kommandos `s` und `t` der Konsole, angehalten und beim Spielen.

## Werkzeuge

| Aufruf | Zweck |
|---|---|
| `tools/mon.py 5` | 5 Sekunden seriell mitlesen, ohne das Board neu zu starten |
| `tools/mon.py 2 s t` | Kommandos an die Konsole schicken, dann 2 Sekunden mitlesen |
| `tools/uisim/run.sh` | Anzeige am PC zeichnen (`tools/uisim/out/`) und Texte prüfen |
| `tools/uisim/out/uisim fuzz 3000` | Zufallstest der Zeichenroutinen |
| `tools/uisim/out/uisim reste 3000` | prüft an zufälligen Inhalten, dass nach einem Wechsel nichts vom vorigen Bild stehen bleibt, läuft in `run.sh` mit |
| `tools/uisim/out/uisim symbole` | prüft, dass die Symbole neben den Tastern mittig stehen und beim Drehen des Bilds auf dem Glas an derselben Stelle bleiben, läuft in `run.sh` mit |
| `tools/uisim/docs.sh` | die Bilder der Anzeige für diese Dokumentation neu erzeugen |
| `tools/webmock.py` | Attrappe des Radios für die Arbeit an der Weboberfläche |
| `tools/webmock.py 8765 sta demo` | dasselbe mit den Beispieldaten dieser Dokumentation |
| `tools/streamtest/run.sh URL 5` | Stream-Client und Dekoder am PC 5 Sekunden gegen einen Sender testen |
| `tools/streamtest/fuzz_server.py` | Testserver mit kaputten Antworten |
| `tools/webflasher/webflasher.py build` | Web-Flasher und Dateien für das Release aus dem letzten Build zusammenstellen |
| `tools/webflasher/webflasher.py serve` | den Web-Flasher am eigenen Rechner öffnen, auch mit nachgestelltem Board |
| `tools/webflasher/webflasher.py compare ADRESSE` | die veröffentlichte Seite mit der eigenen vergleichen |
| `tools/webflasher/test_webflasher.py` | Tests des Web-Flashers ohne Board, in Chrome und Firefox, soweit installiert |
| `python3 tools/mkfont.py` | Schriften neu erzeugen. Braucht Pillow, Inter und Font Awesome 4, die Pfade stehen oben im Skript |

`tools/mon.py` findet den Port selbst, solange genau ein Board mit dem USB-Wandler CH9102 angeschlossen ist. Sonst gibst Du den Port mit der Umgebungsvariable `RADIO_PORT` vor:

```bash
RADIO_PORT=/dev/ttyACM0 tools/mon.py 2 s
```

### Web-Flasher

`build` prüft das Ergebnis von `tools/idf.sh build` und schreibt nach `tools/webflasher/out/`: in `site` die fertige Webseite, in `release` die Dateien `TTGO-Radio-<Version>-full.bin` und `TTGO-Radio-<Version>-update.bin`. Beide enthalten genau die Bytes, die auch die Seite schreibt. Danach zeigt `serve` die Seite unter `http://localhost:8642/`, dort schreibt sie auf ein angeschlossenes Board. Unter `http://localhost:8642/_sim/` läuft dieselbe Seite mit einem nachgestellten Board.

```bash
tools/webflasher/webflasher.py build
```

```bash
tools/webflasher/webflasher.py serve
```

Ein Update erkennt die Seite an der Partitionstabelle: Stimmt ihre Prüfsumme auf dem Board mit der eigenen überein, schreibt sie nur das Programm ab `0x20000`. Sonst leert sie `nvs` und `stations` und schreibt Bootloader, Programm und zuletzt die Partitionstabelle. So gilt ein abgebrochener Versuch beim nächsten Mal wieder als erste Installation. Eine Änderung an `partitions.csv` macht deshalb aus jedem Update eine erste Installation.

## Serielle Konsole

115200 Baud, `h` zeigt die Liste der Kommandos. Log und Antworten sind deutsch.

| Kommando | Wirkung |
|---|---|
| `s` | Zustand von WLAN, Bluetooth und Wiedergabe, freier Arbeitsspeicher |
| `t` | Tasks mit Stack-Reserve und Rechenzeit |
| `n`, `p`, `play N`, `stop`, `go` | Sender wechseln (`N` ist der Platz, gezählt ab 0), Wiedergabe anhalten und starten |
| `v N` | Lautstärke |
| `scan`, `devs`, `sel N`, `forget` | Bluetooth-Geräte suchen, auflisten, wählen, vergessen |
| `ap`, `apoff` | Einrichtung über den Zugangspunkt starten und beenden |
| `btn t`, `btn b`, `btn T`, `btn B`, `btn x` | Taster simulieren: oben kurz, unten kurz, oben halten, unten halten, beide |
| `sink 1`, `sink 0` | Test-Abnehmer anstelle eines Bluetooth-Geräts, misst Pegel und Lieferquote. Ruht, solange ein Gerät verbunden ist |
| `lang de`, `lang en` | Sprache |
| `flip`, `lcd` | Bild drehen, Testbild zeigen |
| `http GET /api/status` | die eigene Weboberfläche abrufen, ohne WLAN |
| `wifireset` | gespeichertes WLAN löschen |
| `reboot` | Neustart |

Das Log enthält den Namen des WLANs und Adressen von Geräten. Entferne beides, bevor Du einen Mitschnitt veröffentlichst.

## Schnittstelle der Weboberfläche

| Pfad | Inhalt |
|---|---|
| `GET /` | die Seite |
| `GET /api/status` | Zustand als JSON |
| `GET /api/stations`, `POST /api/stations` | ganze Senderliste lesen und ersetzen, Format siehe [Senderliste](#senderliste) |
| `POST /api/stations/order` | sortieren: Revision, danach 70 Zeilen mit den bisherigen Plätzen ab 0 in neuer Reihenfolge |
| `POST /api/station` | einen Platz ändern: je eine Zeile für Revision, Platz ab 0, Kurzname, Name, Adresse und Favorit. Drei leere Texte und `0` leeren den Platz |
| `POST /api/cmd?c=...` | Kommandos: `next`, `prev`, `play`, `stop`, `toggle`, `vol`, `fav` (0 oder 1, Weiterschalten nur durch die Favoriten), `flip`, `bright` (Helligkeit des Displays, 5 bis 100), `lang`, `btscan`, `btsel`, `btforget`, `setup`, `restart` |
| `GET /api/bt` | Treffer der Bluetooth-Suche |
| `GET /api/screenshot` | Inhalt des Displays als BMP-Datei, 240x135 Pixel mit 16 Bit, 64.866 Byte. Kommt keine Aufnahme zustande, antwortet das Radio mit 503 und einem Text |
| `GET /api/wifiscan` | gefundene WLANs |
| `POST /api/wifi` | neue WLAN-Zugangsdaten |

Die Weboberfläche hat kein Passwort. Der Zugangspunkt der Einrichtung ist offen, das WLAN-Passwort geht dabei unverschlüsselt über Funk.

Änderungen (alle `POST`-Anfragen) nimmt das Radio von einer Webseite nur an, wenn es sie selbst ausgeliefert hat. Dafür vergleicht es die Kopfzeilen `Origin` und `Host` und lehnt eine fremde Seite mit 403 ab. Programme wie `curl` schicken keine Kopfzeile `Origin` und sind davon nicht betroffen. Gegen eine fremde Seite, die ihren eigenen Servernamen auf die Adresse des Radios umlenkt (DNS-Rebinding), gibt es keinen Schutz.

## Senderliste

Der Text beginnt mit einer Zeile, die nur die Revision enthält. Es folgen genau 70 Zeilen der Form `Kurzname<TAB>Name<TAB>Adresse<TAB>0|1`, die letzte Angabe kennzeichnet einen Favoriten. Ein freier Platz hat drei leere Texte und `0`. Erlaubt sind 23, 63 und 255 Byte UTF-8 ohne Steuerzeichen.

Jede Änderung nennt die Revision, auf der sie beruht. Das Radio antwortet mit 200 und der neuen Revision, mit 400 und dem Grund bei fehlerhaften Angaben, mit 409 bei einer veralteten Revision und mit 500, wenn das Speichern scheitert.

In der Partition `stations` liegen zwei Stände zu je 32 KB. Geschrieben wird immer in den freien. Der Kopf mit der Prüfsumme kommt zuletzt, bis dahin gilt der alte Stand, auch nach einem Stromausfall. Gelesen wird direkt aus dem Flash, die Liste belegt keinen Arbeitsspeicher. Beim Löschen eines Sektors stehen beide Kerne kurz still, nach jedem folgt deshalb eine Pause von 100 ms (`ERASE_PAUSE_MS` in `main/settings.c`).

Das Dateiformat für Export und Import prüft und erzeugt allein der Browser: `format`, `version` und `stations` mit 70 Einträgen aus `slot` (ab 1), `shortName`, `name`, `url` und `preset`.

## Bildschirmfoto

Das Bild wird aus dem Speicher des Displays zurückgelesen und zeigt deshalb auch Zeichenfehler. Nicht zu sehen sind Farbreihenfolge, Versatz auf dem Glas und Drehrichtung, das Bild steht immer aufrecht. Der ST7789 gibt die Daten über dieselbe Leitung zurück, über die er sie bekommt (GPIO19). Gelesen wird mit 2,5 MHz über einen zweiten Zugang zum SPI-Bus.

Der Webserver fordert je drei Zeilen mit `app_screenshot_read()` an, gelesen werden sie im Task der Steuerung. Vom ersten bis zum letzten Block zeichnet die Steuerung nicht. Bleibt der nächste Block 2 Sekunden aus oder dauert die Aufnahme länger als 6 Sekunden, zeichnet sie von selbst weiter. Vor jedem Block wartet der Webserver, bis genug Arbeitsspeicher frei ist (`wait_for_heap()` in `main/web.c`), weil ungesendete Daten beim Spielen sonst die Reserve der Tonstrecke aufbrauchen. Das PNG erzeugt der Browser.

## Formatierung

Einrückung und Klammerstellung legt `.clang-format` fest. `clang-format` gehört zu den Werkzeugen des IDF (esp-clang). Fehlt es, installiert es `idf_tools.py install esp-clang`.

```bash
~/.espressif/tools/esp-clang/*/esp-clang/bin/clang-format -i main/radio.c
```

`main/fonts.c` und `main/fonts.h` sind erzeugte Dateien und über `.clang-format-ignore` ausgenommen.

[Nach oben](#entwicklung) | [Dokumentation](../README.de.md#dokumentation) | [Funktionsprinzip](HOW-IT-WORKS.de.md) | [Lizenzen](LICENSES.de.md)

# TTGO-Radio

**Language / Sprache: [English](README.md) | Deutsch**

[Web-Flasher](https://diylab-de.github.io/TTGO-Radio/) | [Installation](docs/INSTALLATION.de.md) | [Bedienung](docs/USER-GUIDE.de.md) | [Weboberfläche](docs/WEB-INTERFACE.de.md) | [Funktionsprinzip](docs/HOW-IT-WORKS.de.md) | [Fehlerbehebung](docs/TROUBLESHOOTING.de.md)

TTGO-Radio macht aus einem LilyGO TTGO T-Display ein Internetradio. Das kleine Board mit eingebautem Display und zwei Tastern ist die ganze Hardware: kein Verstärker, keine Soundkarte, kein Löten. Es holt den Sender über WLAN, dekodiert ihn, **sendet** den Ton über Bluetooth an Deinen Lautsprecher oder Kopfhörer und liefert gleichzeitig seine eigene Weboberfläche aus.

## Installieren: [Web-Flasher im Browser öffnen](https://diylab-de.github.io/TTGO-Radio/)

Board per USB an einen Computer anschließen, die Seite in Chrome, Edge oder Firefox öffnen und auf **Verbinden** klicken. Außer dem Browser brauchst Du kein Programm, und das Schreiben der Firmware dauert keine Minute. Alle Schritte mit Bildern: [Mit dem Web-Flasher aufspielen](docs/INSTALLATION.de.md#mit-dem-web-flasher-aufspielen).

[<img src="docs/images/radio.jpg" alt="TTGO-Radio auf einem T-Display beim Spielen" width="720">](docs/USER-GUIDE.de.md)

> **Vor dem Kauf auf die Ausführung achten:** Das T-Display gibt es mit 4 MB und mit 16 MB Flash. TTGO-Radio braucht die Ausführung mit **16 MB**. Auf einem Board mit 4 MB startet es nicht. Gemeint ist das einfache T-Display mit dem ESP32, nicht das T-Display-S3 oder ein anderes Modell der Reihe.

| Bestellnummer (SKU) | Name im Shop | Was es ist | Für TTGO-Radio |
|---|---|---|---|
| **Q125-A** | 16MB | Board ohne Gehäuse | geeignet |
| **K198-A** | 16MB With Shell Soldered | Board mit Gehäuse | geeignet |
| **K164-A** | 16MB With Shell Non-Soldered | Board mit Gehäuse | geeignet |
| Q224-A | 4MB | Board ohne Gehäuse | **nicht** geeignet |
| K163-A | 4MB With Shell | Board mit Gehäuse | **nicht** geeignet |

Die Bestellnummern stammen aus dem [Shop von LilyGO](https://lilygo.cc/products/t-display), Stand Dezember 2026. Vorausgewählt ist dort die Ausführung mit 4 MB. Worauf sich "Soldered" (gelötet) bezieht, erklärt der Shop nicht, vermutlich auf die Stiftleisten. Das Radio braucht sie nicht. Technische Daten, Pinbelegung und Schaltplan stehen im [Wiki von LilyGO](https://wiki.lilygo.cc/products/t-display-series/t-display/). **Achtung: Die dort gezeigte Bestellnummer Q224-A ist die Ausführung mit 4 MB und damit das falsche Board.**

Auf dieser Seite: [Was daran besonders ist](#was-daran-besonders-ist) | [Was es kann](#was-es-kann) | [Bilder](#bilder) | [Schnellstart](#schnellstart) | [Gehäuse und Akku](#gehäuse-und-akku) | [So funktioniert es](#so-funktioniert-es) | [Dokumentation](#dokumentation) | [Grenzen](#grenzen-dieser-fassung) | [Lizenz](#lizenz)

## Was daran besonders ist

Ein ESP32 kann Internetradio spielen, und er kann Ton über Bluetooth senden. Schwierig ist, beides gleichzeitig auf diesem Board zu tun, ohne etwas anzubauen. Vier Aufgaben laufen zur selben Zeit auf einem kleinen Chip: den Stream über WLAN **empfangen**, die MP3-Daten **dekodieren**, den fertigen Ton über Bluetooth **senden** und Deinem Handy als **Webserver** antworten. Das müssen sie sich teilen:

| Was da ist | Wie viel |
|---|---|
| Arbeitsspeicher des Chips | 520 KB, ohne den zusätzlichen Speicherbaustein (PSRAM), den viele andere Boards tragen |
| Frei, wenn WLAN, Bluetooth und Webserver gestartet sind | 83 KB, gemessen |
| Frei, während ein Sender spielt | meist 39 KB, gemessen |
| Zum Vergleich: eine Sekunde fertiger Ton | 172 KB, gerechnet |
| Zum Vergleich: ein vollständiges Bild des Displays | 63 KB, gerechnet |
| Antennen für WLAN und Bluetooth | eine, beide wechseln sich ab |

Nicht einmal eine Sekunde fertiger Ton passt in den freien Speicher. Dass es trotzdem spielt, liegt an vielen kleinen Entscheidungen:

- **Der Vorrat liegt dort, wo er klein ist.** Eine halbe Sekunde Musik hebt das Radio auf, solange sie noch als MP3 komprimiert ist. Als fertiger Ton liegen nur 52 Millisekunden bereit.
- **Eine schlechte Verbindung bringt es nicht zum Absturz.** Während ein Kopfhörer in den Keller und zurück getragen wurde, stockte die Bluetooth-Strecke zweimal für etwa eine halbe Minute. Der freie Speicher fiel nie unter 15,1 KB, beide Verbindungen hielten, und die Tondaten flossen von selbst wieder. In einer früheren Fassung blieben bei einem solchen Test nur 2,9 KB.
- **70 Sender belegen keinen Arbeitsspeicher.** Die Liste bleibt im Flash und wird direkt von dort gelesen. Mit der Seite der Weboberfläche ist es genauso.
- **Die Zahlen lassen sich nachprüfen.** Das [Funktionsprinzip](docs/HOW-IT-WORKS.de.md) sagt, woher sie stammen: am Board gemessen, gerechnet oder im Quellcode gelesen. Auch was nicht geprüft ist, steht da, unter [Grenzen](#grenzen-dieser-fassung).

## Was es kann

- **Internetradio in MP3**, Mono und Stereo, mit dem Titel des laufenden Stücks, wenn der Sender ihn mitschickt. 70 Sender sind schon gespeichert, zehn davon als Favoriten.
- **Ton über Bluetooth**: Lautsprecher oder Kopfhörer suchen, einmal koppeln, danach verbindet sich das Radio von selbst. Wenn das Gerät es zulässt, stellt das Radio direkt dessen Lautstärke.
- **Bedienung mit zwei Tastern**: Kurz drücken wechselt den Sender, halten ändert die Lautstärke, beide zusammen öffnen das Menü.
- **Weboberfläche** für Handy und Computer: Sender bearbeiten, sortieren, exportieren und importieren, Bluetooth-Geräte suchen, WLAN ändern, Helligkeit einstellen, Bildschirmfoto speichern.
- **Einrichtung ohne Computer**: Das Radio öffnet ein eigenes WLAN, Dein Netz trägst Du am Handy ein.
- **Deutsch und Englisch**, umschaltbar am Gerät und in der Weboberfläche.
- **Ruhige Anzeige** ohne Animationen. Nur die Pegelanzeige bewegt sich mit dem Ton.

## Bilder

Vom Aufspielen bis zur eigenen Senderliste. Die Bilder der Anzeige sind am PC mit dem Zeichencode des Radios entstanden, dreifach vergrößert. Web-Flasher und Weboberfläche zeigen Beispieldaten. Ein Klick auf ein Bild öffnet es in voller Größe.

| 1. Aus dem Browser aufspielen | 2. WLAN am Handy eintragen |
|---|---|
| [<img src="docs/images/flasher-start-de.png" alt="Startseite des Web-Flashers mit dem Knopf zum Verbinden" width="480">](docs/images/flasher-start-de.png) | [<img src="docs/images/web-setup-de.png" alt="Einrichtung des WLANs am Handy mit den gefundenen Netzen" width="240">](docs/images/web-setup-de.png) |

| 3. Lautsprecher wählen | 4. Hören | 5. Lautstärke: Taster halten |
|---|---|---|
| [![Liste der gefundenen Bluetooth-Geräte](docs/images/display-devices-de.png)](docs/images/display-devices-de.png) | [![Hauptansicht beim Spielen](docs/images/display-main-de.png)](docs/images/display-main-de.png) | [![Ansicht der Lautstärke](docs/images/display-volume-de.png)](docs/images/display-volume-de.png) |
| **Menü: beide Taster** | **Anleitung zum Einrichten des WLANs** | **Infoseite mit der Adresse** |
| [![Menü](docs/images/display-menu-de.png)](docs/images/display-menu-de.png) | [![Anleitung zum Einrichten des WLANs](docs/images/display-setup-de.png)](docs/images/display-setup-de.png) | [![Infoseite mit Adresse und Version](docs/images/display-info-de.png)](docs/images/display-info-de.png) |

| 6. Vom Handy aus bedienen | 7. Sender bearbeiten, Lautsprecher suchen | 8. Eigene Liste importieren |
|---|---|---|
| [<img src="docs/images/web-phone-de.png" alt="Weboberfläche am Handy mit dem laufenden Sender und der Senderliste" width="240">](docs/images/web-phone-de.png) | [<img src="docs/images/web-edit-de.png" alt="Formular für einen Sender mit Kurzname, Name und Adresse" width="240">](docs/images/web-edit-de.png)<br>[<img src="docs/images/web-bluetooth-de.png" alt="Bereich Bluetooth mit den gefundenen Geräten" width="240">](docs/images/web-bluetooth-de.png) | [<img src="docs/images/web-import-de.png" alt="Vorschau einer eingelesenen Senderliste vor dem Speichern" width="240">](docs/images/web-import-de.png) |

## Schnellstart

1. **Firmware aufspielen.** Board per USB an einen Computer anschließen und den [Web-Flasher](https://diylab-de.github.io/TTGO-Radio/) öffnen. Mit Handy oder Tablet geht das nicht. Die anderen Wege, die Dateien aus dem [neuesten Release](https://github.com/DIYLAB-DE/TTGO-Radio/releases/latest) mit `esptool` und das Selbstbauen, stehen wie die genauen Schritte unter [Installation](docs/INSTALLATION.de.md#mit-dem-web-flasher-aufspielen).
2. **Sprache umstellen.** Das Radio startet auf Englisch. Drück beide Taster zusammen, dann fünfmal den unteren Taster, bis **Language: English** markiert ist, und dann den oberen Taster. Der Eintrag heißt danach **Sprache: Deutsch**.
3. **WLAN einrichten.** Am Handy das WLAN **TTGO-Radio** wählen, im Browser `http://192.168.4.1` öffnen, Dein Netz auswählen und das Passwort eintragen.
4. **Lautsprecher koppeln.** Lautsprecher oder Kopfhörer in den Kopplungsmodus bringen, im Menü **Bluetooth-Gerät suchen** wählen und das Gerät auswählen.

Etwa eine Sekunde, nachdem die Bluetooth-Verbindung steht, startet das Radio den ersten Sender.

| Taster | Wirkung |
|---|---|
| kurz drücken | nächster oder vorheriger Sender |
| halten | Lautstärke lauter oder leiser |
| beide zusammen | Menü |

## Gehäuse und Akku

**Gehäuse.** LilyGO verkauft das Board auch mit Gehäuse, siehe die Bestellnummern oben auf dieser Seite. Für das Board ohne Gehäuse gibt es ein Modell für den 3D-Drucker: [LILYGO TTGO - Ultraslim Enclosure](https://makerworld.com/de/models/2501807-lilygo-ttgo-ultraslim-enclosure) von BAUGR STUDIO auf MakerWorld. Laut der Seite schnappt der Deckel ohne Schrauben ein, USB-Anschluss und Taster bleiben zugänglich. Es ist das Werk eines anderen Autors, gehört nicht zu diesem Projekt und ist nur für den persönlichen Gebrauch bestimmt.

**Akku.** Akkubetrieb ist möglich. Laut LilyGO hat das Board einen Anschluss im Raster 1,25 mm für einen einzelligen LiPo-Akku und eine Ladeschaltung, die ihn über USB lädt. Mit dieser Firmware ist das noch nicht getestet, und einen Ladestand zeigt das Display nicht an. Vergleich vor dem Anstecken die Polung. Mehr dazu: [Läuft es mit einem Akku?](docs/TROUBLESHOOTING.de.md#häufige-fragen)

## So funktioniert es

```mermaid
%%{init: {"flowchart": {"rankSpacing": 32, "nodeSpacing": 36, "subGraphTitleMargin": {"top": 4, "bottom": 18}}}}%%
flowchart TB
    ST([Sender im Internet]) -->|MP3 über WLAN| NET
    subgraph BOARD["T-Display mit dem ESP32"]
        NET["Stream holen<br>Musiktitel herausnehmen"] --> B1[("MP3-Puffer<br>8 KB, halbe Sekunde")]
        B1 --> DEC["MP3 dekodieren<br>44,1 kHz Stereo"]
        DEC --> B2[("Tonpuffer<br>9 KB, 52 ms")]
        B2 --> BT["Bluetooth-Quelle<br>komprimieren und senden"]
        BTN[Zwei Taster] --> CTL["Steuerung<br>eine Stelle entscheidet"]
        CTL --> DSP[Display]
        CTL <--> WEB[Webserver]
        CTL -->|welcher Sender| NET
    end
    BT -->|Ton über Bluetooth| SP(["Lautsprecher,<br>Kopfhörer"])
    WEB <-->|Webseite über WLAN| PH([Handy oder Computer])
```

**WLAN und die geteilte Antenne.** Das Radio meldet sich in Deinem Heimnetz an wie jedes andere Gerät. Kennt es noch keins, öffnet es ein eigenes WLAN, und Du wählst Dein Netz am Handy aus. WLAN und Bluetooth benutzen dasselbe Band bei 2,4 GHz, und der Chip hat dafür nur eine Antenne. Er schaltet so schnell hin und her, dass beides gleichzeitig zu laufen scheint. Was dazwischen verloren geht, wird noch einmal gesendet. Genauer: [Eine Antenne](docs/HOW-IT-WORKS.de.md#eine-antenne-für-zwei-funksysteme), [Der Weg ins WLAN](docs/HOW-IT-WORKS.de.md#der-weg-ins-wlan)

**Stream holen und Vorrat halten.** Ein Sender ist ein Download, der nie endet. Das Radio ruft ihn ab wie ein Browser eine Seite, folgt Weiterleitungen und Wiedergabelisten und fischt die Musiktitel heraus, die zwischen den Tondaten stecken. Die MP3-Daten kommen in einen Puffer von 8 KB. Das ist eine halbe Sekunde Musik, genug für kurze Lücken im Empfang. Genauer: [Der Weg des Tons](docs/HOW-IT-WORKS.de.md#der-weg-des-tons), [Den Stream holen](docs/HOW-IT-WORKS.de.md#den-stream-holen)

**MP3 dekodieren.** Der Dekoder macht aus den komprimierten Daten fertigen Ton und rechnet ihn auf 44,1 kHz Stereo um, egal was der Sender schickt. Die Rechenleistung ist nicht die Schwierigkeit, dafür genügt etwa ein Fünftel eines der beiden Prozessorkerne. Der Dekoder ist aber mit 30 KB der größte einzelne Verbraucher von Arbeitsspeicher. Geladen wird er deshalb nur, solange etwas spielt. Genauer: [Der Dekoder nur bei Bedarf](docs/HOW-IT-WORKS.de.md#der-dekoder-nur-bei-bedarf)

**Den Ton über Bluetooth senden.** Das Radio ist kein Bluetooth-Lautsprecher, sondern die andere Seite: die **Quelle**, wie ein Handy, das Musik abspielt. Es sucht den Lautsprecher, koppelt sich mit ihm, öffnet den Tonkanal, komprimiert den Ton für die Übertragung neu und sendet ihn. Eine Quelle muss in gleichmäßigem Takt liefern, etwa alle 30 Millisekunden, egal was das Internet gerade macht. Dieser Takt gibt deshalb das Tempo für alles davor an: Erst wenn Bluetooth Ton abgeholt hat, arbeitet der Dekoder weiter, und erst wenn der Dekoder Platz geschaffen hat, holt das Radio mehr vom Sender. Kommen Pakete nicht durch, verhindert eine Bremse, dass sie den Speicher füllen. Genauer: [Das Radio als Bluetooth-Quelle](docs/HOW-IT-WORKS.de.md#das-radio-als-bluetooth-quelle), [Zwei Takte](docs/HOW-IT-WORKS.de.md#zwei-takte), [Wenn die Funkstrecke stockt](docs/HOW-IT-WORKS.de.md#wenn-die-funkstrecke-stockt)

**Webserver und Weboberfläche.** Das Radio liefert seine Weboberfläche selbst aus, ohne App und ohne Dienst im Internet. Die Seite von 47 KB geht direkt aus dem Flash hinaus. Sortieren, Suchen und das Prüfen einer eingelesenen Datei übernimmt der Browser. Das Radio beantwortet eine Anfrage nach der anderen und hält höchstens drei Verbindungen offen, damit Besucher nicht seinen Speicher aufbrauchen. Genauer: [Eine Weboberfläche ohne Extras](docs/HOW-IT-WORKS.de.md#eine-weboberfläche-ohne-extras)

**Steuerung und Anzeige.** Taster, Weboberfläche und die Tasten am Lautsprecher geben nur Nachrichten ab, und eine einzige Stelle im Programm entscheidet, was geschieht. Sie zeichnet auch das Display. Weil ein vollständiges Bild zu viel Speicher belegen würde, zeichnet sie nur die Felder, die sich geändert haben, in Streifen von vier Zeilen. Genauer: [Überblick](docs/HOW-IT-WORKS.de.md#überblick), [Eine Anzeige ohne Bildspeicher](docs/HOW-IT-WORKS.de.md#eine-anzeige-ohne-bildspeicher)

## Dokumentation

| Thema | Seite |
|---|---|
| Board, Firmware, erster Start, WLAN und Lautsprecher | [Installation](docs/INSTALLATION.de.md) |
| Taster, Ansichten, Symbole und Menü | [Bedienung](docs/USER-GUIDE.de.md) |
| Senderliste, Favoriten, Export und Import, Bildschirmfoto | [Weboberfläche](docs/WEB-INTERFACE.de.md) |
| WLAN, Bluetooth, Weboberfläche und MP3 gleichzeitig auf einem kleinen Chip | [Funktionsprinzip](docs/HOW-IT-WORKS.de.md) |
| Bauen, Aufbau des Codes, Werkzeuge, Schnittstelle | [Entwicklung](docs/DEVELOPMENT.de.md) |
| Wenn etwas nicht klappt | [Fehlerbehebung](docs/TROUBLESHOOTING.de.md) |
| Herkunft und Lizenzen der Fremdanteile | [Lizenzen](docs/LICENSES.de.md) |
| Was in jeder Version neu ist, auf Englisch | [Changelog](CHANGELOG.md) |

## Grenzen dieser Fassung

- **Nur MP3.** Sender in AAC oder anderen Formaten lehnt das Radio mit einer Meldung ab. Sender, die MP3 ohne feste Bitrate schicken ("freies Format"), bleiben stumm.
- **Ton nur über Bluetooth.** Den I2S-Bus benutzt die Firmware nicht. Ein externer DAC oder ein Verstärker am Board bleibt stumm, siehe [Häufige Fragen](docs/TROUBLESHOOTING.de.md#häufige-fragen).
- **https ist unzuverlässig.** Die Verschlüsselung braucht mehr Arbeitsspeicher am Stück, als beim Spielen frei ist. Der Ton solcher Sender bricht alle paar Sekunden ab. Von den 70 gespeicherten Sendern betrifft das einen, JazzRadio 106.8.
- **Die Weboberfläche hat kein Passwort.** Jeder in Deinem WLAN kann das Radio bedienen. Ins Internet gehört sie nicht, richte also keine Portweiterleitung dafür ein.
- **Das WLAN für die Einrichtung ist offen.** Dein WLAN-Passwort geht bei der Einrichtung unverschlüsselt über Funk.
- **Nur 2,4 GHz.** WLAN mit 5 GHz kennt der ESP32 nicht.
- **Mit zwei Geräten getestet.** Bisher lief das Radio mit einem Bluetooth-Lautsprecher und einem Kopfhörer. Andere Geräte sollten gehen, sind aber nicht ausprobiert.
- **Nicht alles ist geprüft.** Die längste beobachtete Wiedergabe dauerte fünf Stunden. Offen sind noch der Höreindruck über lange Zeit, die Wiedergabe bei schlechtem WLAN-Empfang, die Tasten am Lautsprecher und der Betrieb mit Akku.
- **Log und serielle Konsole sind deutsch.** Sie sind für die Entwicklung gedacht und zum Hören nicht nötig.

## Lizenz

Der Quellcode von TTGO-Radio steht unter der [GPL-3.0](LICENSE) mit [zusätzlichen Erlaubnissen](ADDITIONAL-PERMISSION.md) für die Weitergabe zusammen mit dem Helix-MP3-Dekoder und mit den Bibliotheken für WLAN, Bluetooth und den Prozessor, die ESP-IDF nur als Binärdateien liefert. Bibliotheken, Schriften und Symbole behalten ihre eigenen Lizenzen, siehe [Lizenzen](docs/LICENSES.de.md).

[Nach oben](#ttgo-radio) | [Installation](docs/INSTALLATION.de.md) | [Bedienung](docs/USER-GUIDE.de.md) | [Funktionsprinzip](docs/HOW-IT-WORKS.de.md)

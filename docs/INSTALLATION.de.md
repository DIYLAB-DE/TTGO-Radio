# Installation

**Language / Sprache: [English](INSTALLATION.md) | Deutsch**

[TTGO-Radio](../README.de.md) > [Dokumentation](../README.de.md#dokumentation) > Installation

[Was Du brauchst](#was-du-brauchst) | [Web-Flasher](#mit-dem-web-flasher-aufspielen) | [esptool](#mit-esptool-aufspielen) | [Selbst bauen](#selbst-bauen) | [Erster Start](#erster-start) | [WLAN](#wlan-einrichten) | [Lautsprecher](#lautsprecher-koppeln)

## Was Du brauchst

- Ein **LilyGO TTGO T-Display** mit dem ESP32 und **16 MB Flash**. Im [Shop von LilyGO](https://lilygo.cc/products/t-display) ist das die Bestellnummer **Q125-A**, mit Gehäuse K198-A und K164-A (Stand Dezember 2026). Das Board gibt es auch mit 4 MB (Q224-A und K163-A), darauf startet das Radio nicht.
- Ein USB-Kabel, das Daten überträgt. Viele Ladekabel führen nur Strom, der Computer findet das Board dann nicht.
- Einen Bluetooth-Lautsprecher oder Bluetooth-Kopfhörer. Ein Handy eignet sich nicht als Empfänger: Handys senden Ton über Bluetooth, sie nehmen ihn in der Regel nicht an.
- Ein WLAN mit 2,4 GHz und Zugang zum Internet.
- Einen Computer zum Aufspielen der Firmware und ein Handy oder einen Computer zum Einrichten des WLANs.

Nach der Installation braucht das Radio nur noch Strom, keinen Computer. Der Strom kommt über USB oder aus einem Akku. Mit dieser Firmware ist der Akkubetrieb noch nicht getestet, siehe [Häufige Fragen](TROUBLESHOOTING.de.md#häufige-fragen).

## Mit dem Web-Flasher aufspielen

Das ist der einfachste und empfohlene Weg, für das erste Mal und für jedes Update. Der Web-Flasher ist eine Webseite, die die fertige Firmware aus dem Browser auf das Board schreibt. Eine Datei musst Du dafür nicht herunterladen, und außer dem Browser brauchst Du kein Programm. Nur wenn der Computer das Board nicht erkennt, fehlt ihm vielleicht noch ein Treiber, siehe [Fehlerbehebung](TROUBLESHOOTING.de.md#aufspielen).

Du brauchst einen Computer mit einer aktuellen Version von **Chrome, Edge oder Firefox**. Mit Safari, einem Handy oder einem Tablet geht es nicht. Mit einem Board geprüft sind die erste Installation und das Update bisher mit Firefox unter Linux.

**[Web-Flasher für TTGO-Radio](https://diylab-de.github.io/TTGO-Radio/)**

### Schritt für Schritt

1. Schließ das Board mit einem USB-Datenkabel an den Computer an und öffne die Seite. Oben rechts wählst Du die Sprache.
2. Klick auf **Verbinden**. Der Browser zeigt ein Fenster mit den Anschlüssen. Wähl **USB Single Serial**, bei älteren Boards **CP2104 USB to UART Bridge Controller**, und bestätige die Auswahl.
3. Die Seite prüft das Board. Hat es keine 16 MB Flash oder den falschen Chip, sagt sie es und lässt alles, wie es ist.
4. Lies, was die Seite vorhat, und klick auf **Update aufspielen** oder **Löschen und aufspielen**. Erst dann schreibt sie auf das Board.
5. Lass das Kabel stecken und die Seite offen, bis **Fertig** erscheint. Das dauert weniger als eine Minute, das Display bleibt so lange dunkel.

<img src="images/flasher-start-de.png" alt="Startseite des Web-Flashers mit den Schritten und dem Knopf zum Verbinden" width="560">

Nach der ersten Installation geht es mit dem [ersten Start](#erster-start) weiter. Nach einem Update spielt das Radio wie vorher.

### Was mit den gespeicherten Daten geschieht

Die Seite erkennt am Board selbst, ob TTGO-Radio schon darauf ist, und zeigt es vor dem Schreiben an.

| | Update | Erste Installation |
|---|---|---|
| Wann | TTGO-Radio ist schon auf dem Board | das Board ist neu oder trägt ein anderes Programm |
| WLAN, Bluetooth-Gerät, Senderliste und Einstellungen | bleiben erhalten | werden gelöscht, das Radio beginnt von vorn |
| Senderliste vorher exportieren | nicht nötig | nur, wenn auf dem Board schon ein TTGO-Radio läuft |

<img src="images/flasher-update-de.png" alt="Der Web-Flasher hat ein Board mit TTGO-Radio gefunden und bietet ein Update an" width="560">

Vor der ersten Installation verlangt die Seite eine Bestätigung, vorher ist der Knopf gesperrt. Eine Kopie des bisherigen Programms legt sie nicht an.

<img src="images/flasher-first-de.png" alt="Der Web-Flasher kündigt die erste Installation an und verlangt eine Bestätigung zum Löschen" width="560">

Kündigt die Seite die erste Installation an, obwohl TTGO-Radio auf dem Board läuft, klick auf **Abbrechen** und [exportiere zuerst Deine Senderliste](WEB-INTERFACE.de.md#exportieren-und-importieren). Das kann vorkommen, wenn die Firmware auf dem Board den Flash anders aufteilt.

### Wenn das Aufspielen abbricht

Wird das Kabel abgezogen oder die Seite geschlossen, während sie schreibt, startet das Radio danach nicht. Das Board nimmt dabei keinen Schaden: Schließ es wieder an und wiederhole das Aufspielen. War es ein Update, bleiben die gespeicherten Daten auch dann erhalten. Weitere Hilfe steht unter [Fehlerbehebung](TROUBLESHOOTING.de.md#aufspielen).

Die nächsten beiden Abschnitte beschreiben die anderen Wege: die Dateien aus dem Release mit `esptool` und das Selbstbauen.

## Mit esptool aufspielen

Das Programm `esptool` von Espressif schreibt die Firmware von der Kommandozeile aus. Es braucht Python 3. Installiere es einmal:

```bash
python3 -m pip install esptool
```

### Board prüfen

Schließe das Board an und frage seinen Flash ab:

```bash
esptool flash-id
```

In der Ausgabe muss die Zeile `Detected flash size: 16MB` stehen. Steht dort `4MB`, passt das Board nicht zu diesem Radio.

Hängen mehrere Boards am Rechner, gib den Port an, zum Beispiel `esptool --port /dev/ttyACM0 flash-id` unter Linux oder `esptool --port COM5 flash-id` unter Windows. Der Port gehört vor den Befehl, auch bei den Befehlen weiter unten. Findet der Computer gar keinen Port, hilft die [Fehlerbehebung](TROUBLESHOOTING.de.md#aufspielen).

> Die Befehle mit `esptool` auf dieser Seite gelten für Version 5. Version 4 heißt `esptool.py` und schreibt die Befehle mit Unterstrich: `flash_id`, `write_flash`, und `--erase-all` bleibt gleich.

### Datei auswählen

Das [neueste Release](https://github.com/DIYLAB-DE/TTGO-Radio/releases/latest) enthält zwei Dateien. Welche Du brauchst, hängt davon ab, ob TTGO-Radio schon auf dem Board ist.

| Datei | Wofür | Adresse | Gespeicherte Daten |
|---|---|---|---|
| `TTGO-Radio-v26.12.26-full.bin` | erste Installation oder Neuanfang | `0x0` | werden gelöscht |
| `TTGO-Radio-v26.12.26-update.bin` | neue Version auf einem Board, auf dem TTGO-Radio schon läuft | `0x20000` | bleiben erhalten |

Mit gespeicherten Daten sind das WLAN, das gekoppelte Bluetooth-Gerät, die Senderliste und alle Einstellungen gemeint.

### Erste Installation

```bash
esptool --baud 921600 write-flash --erase-all 0x0 TTGO-Radio-v26.12.26-full.bin
```

Die Option `--erase-all` leert vorher den ganzen Flash, von einem früheren Programm bleibt so nichts übrig. War das Radio schon auf dem Board, exportiere vorher Deine Senderliste, siehe [Weboberfläche](WEB-INTERFACE.de.md#exportieren-und-importieren).

### Aktualisieren

```bash
esptool --baud 921600 write-flash 0x20000 TTGO-Radio-v26.12.26-update.bin
```

Hier gehört kein `--erase-all` hin, es würde die gespeicherten Daten löschen. Die Adresse muss stimmen: Die Datei enthält nur das Programm und startet nicht ab `0x0`.

Nach dem Schreiben startet das Board von selbst neu. Bricht die Übertragung ab, lass `--baud 921600` weg, dann läuft sie langsamer, aber mit weniger Anspruch an Kabel und Anschluss.

## Selbst bauen

Zum Bauen brauchst Du ESP-IDF 5.5 und den Quellcode des Radios:

```bash
git clone https://github.com/DIYLAB-DE/TTGO-Radio.git
```

```bash
cd TTGO-Radio
```

Unter Linux reichen danach zwei Befehle:

```bash
tools/idf.sh build
```

```bash
tools/idf.sh -b 921600 flash
```

`flash` schreibt das Programm und die Aufteilung des Flashs und lässt die gespeicherten Daten stehen. Was dafür installiert sein muss und wie die Skripte arbeiten, steht unter [Entwicklung](DEVELOPMENT.de.md#voraussetzungen).

## Erster Start

Das Radio startet auf **Englisch**. So stellst Du es auf Deutsch um:

1. Beide Taster zusammen drücken. Das Menü öffnet sich.
2. Den unteren Taster fünfmal drücken, bis **Language: English** markiert ist.
3. Den oberen Taster drücken. Der Eintrag heißt jetzt **Sprache: Deutsch**.
4. Beide Taster zusammen drücken, um das Menü zu verlassen.

Die Weboberfläche hat oben eine Auswahl für die Sprache, auch auf der Einrichtungsseite. Es ist dieselbe Einstellung, beide wechseln immer gemeinsam.

Die deutschen Seiten dieser Dokumentation nennen die deutschen Texte des Radios. Stellst Du nicht um, zeigen Display und Weboberfläche die englischen, zum Beispiel **Find Bluetooth device** statt **Bluetooth-Gerät suchen**.

Ohne gespeichertes WLAN zeigt das Radio gleich die Anleitung zum Einrichten:

![Display bei der Einrichtung mit dem Namen des WLANs, der Adresse und der MAC-Adresse](images/display-setup-de.png)

## WLAN einrichten

1. Wähle am Handy das WLAN **TTGO-Radio**. Es hat kein Passwort. Meldet das Handy, dass dieses WLAN kein Internet hat, bleib trotzdem verbunden.
2. Öffne im Browser die Adresse `http://192.168.4.1`.
3. Tippe Dein Netz in der Liste an. Fehlt es, tippe auf **Netze suchen** oder trage den Namen von Hand ein.
4. Trage das Passwort ein und tippe auf **Speichern und verbinden**.

<img src="images/web-setup-de.png" alt="Einrichtungsseite am Handy mit einer Liste der Netze und einem Feld für das Passwort" width="320">

Das Radio meldet sich jetzt in Deinem WLAN an und zeigt auf dem Display die Adresse der Weboberfläche. Notiere sie Dir oder sieh später im Menü unter **Info** nach. Stelle das Handy wieder auf Dein eigenes WLAN um.

Klappt es nicht, steht das auf dem Display. Das WLAN des Radios bleibt offen, und Du kannst die Angaben auf der Einrichtungsseite berichtigen.

**Falls Dein Router nur bekannte Geräte zulässt:** Gib dort zuerst die MAC-Adresse des Radios frei. Sie steht bei der Einrichtung auf dem Display und auf der Einrichtungsseite.

**Das solltest Du wissen:** Das WLAN des Radios ist offen, Dein Passwort geht bei der Einrichtung deshalb unverschlüsselt über Funk. Das betrifft nur den Moment der Einrichtung. Mach sie dort, wo niemand mithört, oder nimm ein Gastnetz.

## Lautsprecher koppeln

1. Bring den Lautsprecher oder Kopfhörer in den Kopplungsmodus. Wie das geht, steht in der Anleitung des Geräts.
2. Öffne am Radio mit beiden Tastern das Menü, geh mit dem unteren Taster zu **Bluetooth-Gerät suchen** und wähle mit dem oberen Taster aus.
3. Die Suche dauert etwa zehn Sekunden. Danach erscheint die Liste der gefundenen Geräte.
4. Geh mit dem unteren Taster zu Deinem Gerät und wähle es mit dem oberen Taster aus.

![Liste der gefundenen Geräte](images/display-devices-de.png)

Das Radio merkt sich das Gerät und verbindet sich nach jedem Start von selbst. Gemessen mit den getesteten Geräten dauert das nach dem Einschalten meist sechs bis sieben Sekunden. Die Suche gibt es auch in der Weboberfläche.

Etwa eine Sekunde, nachdem die Verbindung steht, beginnt der erste Sender. Die Lautstärke steht am Anfang auf 8 von 20. Wie es weitergeht, steht unter [Bedienung](USER-GUIDE.de.md).

[Nach oben](#installation) | [Dokumentation](../README.de.md#dokumentation) | [Bedienung](USER-GUIDE.de.md) | [Fehlerbehebung](TROUBLESHOOTING.de.md)

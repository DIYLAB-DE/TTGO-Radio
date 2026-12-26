# Fehlerbehebung

**Language / Sprache: [English](TROUBLESHOOTING.md) | Deutsch**

[TTGO-Radio](../README.de.md) > [Dokumentation](../README.de.md#dokumentation) > Fehlerbehebung

[Aufspielen](#aufspielen) | [Meldungen auf dem Display](#meldungen-auf-dem-display) | [WLAN](#wlan) | [Bluetooth](#bluetooth) | [Ton](#ton) | [Weboberfläche](#weboberfläche) | [Häufige Fragen](#häufige-fragen) | [Wenn nichts hilft](#wenn-nichts-hilft)

## Aufspielen

| Was Du siehst | Ursache und Abhilfe |
|---|---|
| Das Board fehlt in der Liste des Browsers, oder `esptool` findet keinen Port | Oft führt das Kabel nur Strom, probier ein anderes. Fehlt das Board auch mit einem guten Kabel, installiere den Treiber für seinen USB-Wandler, je nach Alter des Boards CH9102 oder CP2104 |
| Unter Linux antwortet das Board nie, oder `esptool` meldet `Permission denied` | Dein Benutzerkonto darf nicht auf den Port zugreifen. Bei vielen Distributionen hilft `sudo usermod -aG dialout $USER`, danach neu anmelden. Ein Browser aus Flatpak oder Snap kann zusätzlich gesperrt sein, nimm dann einen aus den Paketen der Distribution |
| **Das Board antwortet nicht**, `esptool` meldet `Failed to connect` | Schließ andere Programme, die den Port benutzen. Hilft das nicht, halte den Taster an GPIO0 gedrückt, drück kurz den kleinen Reset-Taster und versuch es erneut. Lass den Taster erst los, wenn das Board gefunden ist. In der normalen Lage des Bilds ist GPIO0 der untere Taster |
| Die Übertragung bricht ab | Nimm ein anderes Kabel oder einen anderen USB-Anschluss. Im Web-Flasher klickst Du auf **Erneut versuchen**, der nächste Versuch läuft von selbst langsamer und dauert rund zwei Minuten. Bei `esptool` lässt Du `--baud 921600` weg |
| Nach dem Aufspielen bleibt das Display dunkel, oder das Board startet immer wieder neu | Drück kurz den Reset-Taster. Hilft das nicht, wiederhole das Aufspielen. Bei `esptool` prüf vorher mit `esptool flash-id`, ob das Board 16 MB Flash hat, und achte bei der [ersten Installation](INSTALLATION.de.md#erste-installation) auf die Adresse `0x0` |
| Nach einem Update mit `esptool` geht nichts mehr | Die Datei für das Update gehört an die Adresse `0x20000`. Wurde sie woanders hingeschrieben, hilft nur die erste Installation, sie löscht die gespeicherten Daten |

### Meldungen im Web-Flasher

| Meldung | Was Du tun kannst |
|---|---|
| **Dieser Browser kann nicht auf das Board zugreifen** | Öffne die Seite am Computer in einer aktuellen Version von Chrome, Edge oder Firefox |
| **Es wurde kein Anschluss gewählt** | Das Fenster des Browsers wurde ohne Auswahl geschlossen. Klick auf **Erneut versuchen** und wähl den Anschluss aus |
| **Dieses Board hat 4 MB Flash** | TTGO-Radio passt nicht auf dieses Board, es braucht die Ausführung mit 16 MB |
| **Auf diesem Board sitzt ein ...** | Das ist ein anderes Modell. TTGO-Radio läuft nur auf dem T-Display mit dem einfachen ESP32 |
| **Die Verbindung zum Board ist weg** | Schließ das Kabel wieder an und wiederhole das Aufspielen |
| **Die Firmware ließ sich nicht vollständig laden**, **Die geladene Firmware ist beschädigt** | Prüf die Internetverbindung, lade die Seite neu und versuch es noch einmal. Auf das Board wurde nichts geschrieben |
| **Auf dem Board steht nicht das, was geschrieben wurde** | Versuch es noch einmal, am besten mit einem anderen Kabel. Kommt die Meldung immer wieder, ist vielleicht der Flash des Boards defekt |

Bei einem unerwarteten Fehler hilft das Protokoll ganz unten auf der Seite. Es enthält die MAC-Adresse des Boards, entferne sie, bevor Du es veröffentlichst.

## Meldungen auf dem Display

Der Text steht unten links in der Hauptansicht.

| Meldung | Bedeutung | Was Du tun kannst |
|---|---|---|
| **Kein WLAN eingerichtet** | es ist kein Netz gespeichert | WLAN einrichten, siehe [Installation](INSTALLATION.de.md#wlan-einrichten) |
| **WLAN wird verbunden...** | das Radio sucht das gespeicherte Netz und versucht es alle paar Sekunden erneut | bleibt es dabei, siehe [WLAN](#wlan) |
| **Kein Bluetooth-Gerät** | es ist noch kein Lautsprecher gewählt | im Menü **Bluetooth-Gerät suchen** wählen |
| **Warte auf ...** | das genannte Gerät ist nicht verbunden | Gerät einschalten und näher heranholen, siehe [Bluetooth](#bluetooth) |
| **Verbinde...**, **Lädt...** | der Sender wird geöffnet | einen Moment warten |
| **Angehalten** | Du hast die Wiedergabe angehalten | im Menü **Wiedergabe starten** wählen |
| **Sender sendet kein MP3** | der Sender benutzt ein anderes Format, meist AAC | nach einer MP3-Adresse des Senders suchen |
| **Sender nicht gefunden** | der Name des Servers ist unbekannt | Adresse des Senders prüfen. Betrifft es alle Sender, fehlt die Verbindung ins Internet |
| **Sender nicht erreichbar** | der Server antwortet nicht | später versuchen oder Adresse prüfen |
| **Sender meldet Fehler** | der Server antwortet, liefert den Stream aber nicht | oft ist die Adresse veraltet, nach der aktuellen suchen |
| **Sender liefert nichts** | die Verbindung steht, aber es kommen keine Daten | später versuchen |
| **Verbindung getrennt** | der Sender hat die Verbindung beendet | das Radio verbindet sich von selbst neu |
| **Adresse ungültig** | die Adresse ist falsch oder leitet zu oft weiter | Adresse in der [Weboberfläche](WEB-INTERFACE.de.md#bearbeiten-und-hinzufügen) berichtigen |
| **Zu wenig Speicher** | für den Start war nicht genug Speicher frei | das Radio versucht es von selbst erneut. Bleibt es dabei, Sender wechseln oder Radio neu starten |

Nach einem Fehler wartet das Radio eine halbe bis 15 Sekunden bis zum nächsten Versuch. Nur bei einem Sender, der kein MP3 sendet, wartet es eine Stunde, weil ein neuer Versuch daran nichts ändert.

## WLAN

**Mein Netz steht nicht in der Liste.** Der ESP32 empfängt nur WLAN mit 2,4 GHz. Ist am Router nur 5 GHz eingeschaltet, findet das Radio das Netz nicht. Den Namen eines versteckten Netzes kannst Du auch von Hand eintragen.

**Die Verbindung scheitert, obwohl das Passwort stimmt.** Groß- und Kleinschreibung zählen, auch beim Namen. Lässt Dein Router nur bekannte Geräte zu, gib dort die MAC-Adresse des Radios frei. Sie steht bei der Einrichtung und unter **Info**. Netze, die zusätzlich zum Passwort einen Benutzernamen verlangen, wie in vielen Firmen und Hochschulen, werden nicht unterstützt.

**Die Seite `http://192.168.4.1` öffnet sich nicht.** Prüf, ob das Handy noch mit dem WLAN **TTGO-Radio** verbunden ist. Manche Handys verlassen ein WLAN ohne Internet von selbst. Schalte dann für die Einrichtung die mobilen Daten aus. Die Adresse beginnt mit `http://`, nicht mit `https://`. Mehr als zwei Geräte gleichzeitig nimmt das WLAN des Radios nicht an.

**Mein WLAN hat sich geändert.** Wähle im Menü **WLAN einrichten**, siehe [Bedienung](USER-GUIDE.de.md#in-ein-anderes-wlan-umziehen).

## Bluetooth

**Mein Lautsprecher erscheint nicht in der Suche.** Er muss im Kopplungsmodus sein, Einschalten allein genügt nicht. Ist er mit einem Handy verbunden, ist er für andere oft unsichtbar, trenne ihn also zuerst dort. Die Liste fasst bis zu acht Geräte.

**Er wird gefunden, verbindet sich aber nicht.** Lösch die Kopplung am Gerät, wähle in der Weboberfläche **Gerät vergessen** und such erneut. Fragt ein Gerät nach einer PIN, bekommt es vom Radio `0000`.

**Nach dem Einschalten bleibt das Radio bei "Warte auf ...".** Normalerweise dauert die Verbindung sechs bis sieben Sekunden, manchmal um die 20. Manche Lautsprecher verbinden sich zuerst mit dem Handy, an dem sie zuletzt hingen. Dauert es länger als eine Minute, schalte den Lautsprecher aus und wieder ein.

**Mein Handy erscheint nicht in der Liste.** Handys senden Ton, sie nehmen ihn nicht an. Das Radio braucht einen Lautsprecher oder Kopfhörer.

**Die Lautstärketasten am Lautsprecher ändern die Anzeige nicht.** Nicht jedes Gerät meldet seine Lautstärke. Das Radio macht den Ton dann selbst leiser, und beide Regler wirken unabhängig voneinander.

## Ton

**Der Ton setzt ab und zu aus.** Drei Ursachen kommen häufig vor:

1. Schwaches WLAN. Leuchtet im WLAN-Symbol nur ein Bogen oder nur der Punkt, stell das Radio näher an den Router.
2. Schwaches Bluetooth. Wände und Personen stehen dem Funk im Weg. Stell das Radio näher an den Lautsprecher.
3. Ein Sender mit hoher Datenrate. Sender mit 320 kbit/s spielen zwar, bei der Messung wurden aber Lücken gezählt. Ein Stream desselben Senders mit 128 kbit/s fällt dem Radio leichter.

WLAN und Bluetooth teilen sich auf diesem Board eine Antenne. Warum das so empfindlich ist, steht unter [Funktionsprinzip](HOW-IT-WORKS.de.md#eine-antenne-für-zwei-funksysteme).

**Der Ton bricht alle paar Sekunden ab und beginnt wieder.** Das ist typisch für einen Sender mit einer Adresse, die mit `https://` beginnt. Such denselben Sender unter `http://`.

**Der Sender spielt laut Anzeige, aber es ist nichts zu hören.** Prüf, ob die Lautstärke auf 0 steht, am Radio und am Lautsprecher. Bleibt die Pegelanzeige dunkel, obwohl die Lautstärke nicht auf 0 steht, benutzt der Sender vielleicht MP3 ohne feste Bitrate ("freies Format"), das überspringt das Radio.

**Der Senderwechsel dauert einen Moment.** Das Radio wartet 0,7 Sekunden, ob Du weiterschaltest, dann verbindet es sich und sammelt zuerst einen kleinen Vorrat. In einem Versuch mit zehn Sendern kam der Ton nach 0,9 bis 3,0 Sekunden.

**Der Ton stockt, wenn ich nach Netzen suche.** Das ist normal. Bei der Suche hört die Antenne auf anderen Kanälen, und der kleine Vorrat läuft leer.

## Weboberfläche

**Die Seite öffnet sich nicht.** Handy und Radio müssen im selben WLAN sein. Ein Gastnetz ist meist vom übrigen Netz getrennt. Die Adresse kann sich geändert haben, die aktuelle steht im Menü unter **Info**. Schreib `http://` davor, denn manche Browser versuchen zuerst `https://`.

**Die Seite ist langsam oder zeigt "Radio nicht erreichbar...".** Das Radio bearbeitet eine Anfrage nach der anderen und kümmert sich zuerst um den Ton. Schließ andere Fenster, in denen die Seite offen ist.

**"Die Senderliste wurde inzwischen geändert."** Die Liste wurde an anderer Stelle geändert. Lade sie neu und wiederhole Deine Änderung.

**Das Bildschirmfoto klappt nicht.** Das Radio bricht ab, wenn das Bild nicht in wenigen Sekunden durchkommt. Versuch es noch einmal oder geh näher an den Router.

## Häufige Fragen

**Kann ich einen Lautsprecher mit Kabel, einen externen DAC oder einen Verstärker anschließen?** Mit dieser Firmware nicht. Der Ton geht ausschließlich über Bluetooth. Den I2S-Bus benutzt die Firmware nicht, ein angeschlossener DAC oder I2S-Verstärker bleibt deshalb stumm. Der Grundgedanke des Projekts ist, ohne zusätzliche Hardware auszukommen.

Der ESP32 selbst hat I2S, wer die Firmware ändert, könnte es also ergänzen. Die [Pinbelegung im Wiki von LilyGO](https://wiki.lilygo.cc/products/t-display-series/t-display/#pinout) zeigt an der Stiftleiste unter anderem GPIO 25, 26 und 27, und diese Firmware benutzt sie nicht (die im Wiki gezeigte Bestellnummer gehört zur Ausführung mit 4 MB). Vorbereitet oder getestet ist dafür nichts.

Ein möglicher Weg zu einer vorhandenen Anlage ist ein Bluetooth-Empfänger mit Kabelausgang. Für das Radio ist er ein Bluetooth-Lautsprecher wie jeder andere. Auch das ist nicht getestet.

**Läuft es mit einem Akku?** Das ist möglich, aber mit dieser Firmware noch nicht getestet. Laut LilyGO hat das Board eine Ladeschaltung und einen Anschluss im Raster 1,25 mm für einen einzelligen LiPo-Akku. Das Board lädt den Akku, während es an USB hängt. Wie lange das Radio damit läuft, ist nicht gemessen, und einen Ladestand zeigt es nicht an.

Bei der Wahl des Akkus zählen zwei Dinge. **Vergleich vor dem Anstecken die Polung:** Akkus mit passendem Stecker gibt es mit beiden Polungen, und die falsche kann das Board zerstören. Auf dem Foto von LilyGO ist am Anschluss kein Plus oder Minus zu sehen, miss also im Zweifel nach. **Der Akku muss den Ladestrom vertragen:** Laut Schaltplan sind es etwa 500 mA, für sehr kleine Akkus ist das zu viel.

**Geht ein T-Display mit 4 MB?** Nein, die Aufteilung des Flashs braucht 16 MB. Die passenden Bestellnummern stehen oben auf der [Startseite](../README.de.md).

**Braucht das Radio ein Konto oder eine App?** Nein. Es verbindet sich direkt mit dem Sender, den Du gewählt hast. Die Weboberfläche kommt vom Radio selbst.

**Wie setze ich alles zurück?** Wiederhole die [erste Installation](INSTALLATION.de.md#erste-installation) mit `esptool` und `--erase-all`. Das löscht WLAN, Kopplung, Senderliste und Einstellungen. Der Web-Flasher eignet sich dafür nicht, er behält die Daten auf einem Board, auf dem TTGO-Radio schon ist.

**Wie bekomme ich die ursprüngliche Senderliste zurück?** Lösch alle Sender oder importiere eine Liste ohne Sender. Das Radio stellt dann die eingebaute Liste wieder her.

## Wenn nichts hilft

Sieh Dir die [Grenzen](../README.de.md#grenzen-dieser-fassung) an und die offenen Meldungen im [Projekt auf GitHub](https://github.com/DIYLAB-DE/TTGO-Radio/issues). Für eine neue Meldung helfen die Version (Menü, **Info**), die Adresse des Senders, das Modell des Lautsprechers und was auf dem Display steht. Mehr sagt das Log der seriellen Schnittstelle, siehe [Entwicklung](DEVELOPMENT.de.md#serielle-konsole). Es enthält den Namen Deines WLANs und Adressen von Geräten, entferne beides, bevor Du es veröffentlichst.

[Nach oben](#fehlerbehebung) | [Dokumentation](../README.de.md#dokumentation) | [Installation](INSTALLATION.de.md) | [Bedienung](USER-GUIDE.de.md)

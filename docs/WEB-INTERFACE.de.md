# Weboberfläche

**Language / Sprache: [English](WEB-INTERFACE.md) | Deutsch**

[TTGO-Radio](../README.de.md) > [Dokumentation](../README.de.md#dokumentation) > Weboberfläche

[Öffnen](#öffnen) | [Wiedergabe](#wiedergabe) | [Senderliste](#senderliste) | [Exportieren und importieren](#exportieren-und-importieren) | [Bluetooth](#bluetooth) | [Display und Bildschirmfoto](#display-und-bildschirmfoto) | [WLAN](#wlan) | [Sicherheit](#sicherheit)

## Öffnen

Handy oder Computer müssen im selben WLAN sein wie das Radio. Die Adresse steht am Radio im Menü unter **Info**, zum Beispiel `http://192.168.1.57`. Gib sie im Browser mit `http://` davor ein. Viele Router führen das Radio auch unter dem Namen `ttgo-radio` auf.

![Weboberfläche in einem breiten Fenster](images/web-desktop-de.png)

Die Auswahl oben schaltet die Sprache um, zugleich auch auf dem Display des Radios. Daneben stehen das WLAN und das Bluetooth-Gerät, beide grün, wenn die Verbindung steht.

## Wiedergabe

Der Abschnitt **Jetzt läuft** zeigt den Sender, den Titel des Stücks und die Datenrate. Die Pfeile gehen zum vorherigen und zum nächsten Sender, **Stopp** und **Start** halten die Wiedergabe an und starten sie, der Regler stellt die Lautstärke von 0 bis 20.

Einen Sender kannst Du auch direkt aus der Liste starten, mit dem Dreieck vor seinem Namen.

## Senderliste

Die Liste hat 70 feste Plätze. Freie Plätze überspringt das Radio beim Weiterschalten. Im Neuzustand sind alle 70 belegt, zehn davon sind Favoriten.

<img src="images/web-phone-de.png" alt="Weboberfläche am Handy mit der Senderliste" width="320">

### Suchen und Favoriten

- Das Suchfeld findet Sender nach Name und Kurzname.
- **Alle Sender** und **Favoriten** grenzen die Liste ein. Zugleich legen sie fest, durch welche Sender die Taster am Radio gehen. Es ist dieselbe Einstellung wie im Menü.
- Ein Tippen auf den Stern markiert einen Sender als Favorit oder nimmt die Markierung zurück. Das wird sofort gespeichert. Solange es keine Favoriten gibt, gehen die Taster durch alle Sender.

### Bearbeiten und hinzufügen

Der Stift öffnet einen Sender. **+ Sender** unter der Liste legt auf dem ersten freien Platz einen neuen an. Sind alle belegt, lösche vorher einen Sender.

<img src="images/web-edit-de.png" alt="Formular für einen Sender mit Kurzname, Name und Adresse" width="380">

- Der **Kurzname** steht groß auf dem Display des Radios, der **Name** in der Weboberfläche.
- Die **Adresse** beginnt mit `http://` oder `https://`. Möglich sind direkte Adressen eines MP3-Streams und Wiedergabelisten (`.m3u`, `.pls`).
- Die Zahl rechts zeigt, wie viel von der möglichen Länge belegt ist. Umlaute und andere Sonderzeichen zählen mehrfach.

Nimm eine Adresse mit `http://`, wann immer es eine gibt. Die Seite nimmt auch `https://` an, der Ton dieser Sender bricht aber alle paar Sekunden ab, siehe [Funktionsprinzip](HOW-IT-WORKS.de.md#warum-https-und-aac-nicht-gehen). Das Radio spielt nur MP3. Viele Sender mit AAC bieten auch einen MP3-Stream an, die Adresse steht meist auf der Webseite des Senders.

### Sortieren

**Sortieren** öffnet die Liste zum Verschieben. Wähle einen Platz, wähle den neuen Platz und drücke **Verschieben**. Am Computer kannst Du die Sender auch mit der Maus ziehen. Die übrigen rücken nach. Gespeichert wird erst mit **Speichern**.

<img src="images/web-sort-de.png" alt="Sortieren der Senderliste" width="320">

### Was mit der Wiedergabe geschieht

Änderungen an der Liste halten den laufenden Sender nicht an. Nur wenn Du ihn löschst oder er in einer eingelesenen Liste fehlt, wechselt das Radio zu einem anderen. Eine neue Adresse des laufenden Senders gilt ab dem nächsten Start. Spielt er gerade nicht, gilt sie sofort.

Speicherst Du eine Liste ganz ohne Sender, stellt das Radio die eingebaute Liste wieder her.

Wurde die Liste inzwischen an anderer Stelle geändert, zum Beispiel an einem zweiten Handy, meldet die Seite das und bietet an, neu zu laden. So überschreibt keine Änderung die andere.

## Exportieren und importieren

**Exportieren** speichert die ganze Liste als Datei, mit einem Namen wie `ttgo-sender_2026-12-26.json`. Das ist Deine Sicherung vor einer kompletten Neuinstallation.

**Importieren** liest eine solche Datei ein. Bevor etwas gespeichert wird, zeigt die Seite, wie viele Sender und Favoriten die Datei enthält und wie viele Plätze sich ändern würden:

<img src="images/web-import-de.png" alt="Vorschau einer eingelesenen Liste" width="380">

**Speichern** ersetzt die ganze Liste, **Abbrechen** lässt alles, wie es war. Eine fehlerhafte Datei wird abgewiesen, ohne etwas zu ändern. Die Datei darf höchstens 64 KB groß sein.

Enthält die Liste mehr als zehn Favoriten, erscheint beim Exportieren ein Hinweis: Andere Radios mit demselben Dateiformat nehmen höchstens zehn an. Dieses Radio selbst hat keine solche Grenze.

## Bluetooth

<img src="images/web-bluetooth-de.png" alt="Abschnitt Bluetooth mit den gefundenen Geräten" width="380">

**Geräte suchen** sucht zehn Sekunden lang nach Lautsprechern und Kopfhörern. Bring Dein Gerät vorher in den Kopplungsmodus. **Verbinden** wählt ein gefundenes Gerät aus, das Radio merkt es sich. **Gerät vergessen** löscht das gespeicherte Gerät, danach verbindet sich das Radio mit nichts, bis Du ein neues auswählst.

Die Zahl hinter dem Namen ist die Empfangsstärke. Je näher sie an null liegt, desto besser ist der Empfang.

## Display und Bildschirmfoto

<img src="images/web-display-de.png" alt="Abschnitte Display und System" width="380">

Die **Helligkeit** lässt sich von 5 bis 100 Prozent einstellen. Der Regler allein ändert noch nichts, erst **Speichern** stellt das Display um. Unter dem Regler steht der Wert, der gerade am Radio gilt.

**PNG herunterladen** speichert das aktuelle Bild des Radios als `ttgo-radio.png`. Das dauert etwa zwei Sekunden. So lange bleibt die Anzeige stehen, die Musik läuft weiter und die Taster reagieren. Bei schlechtem WLAN-Empfang bricht das Radio nach wenigen Sekunden ab, dann versuch es einfach noch einmal.

> Im Bild ist alles zu sehen, was gerade auf dem Display steht. Unter **Info** sind das auch der Name Deines WLANs und die MAC-Adresse des Radios. Denk daran, bevor Du ein solches Bild weitergibst.

Der Abschnitt **System** zeigt die Version, die MAC-Adresse und die Laufzeit. **Anzeige drehen** dreht das Bild um 180 Grad, **Neu starten** startet das Radio neu.

## WLAN

**WLAN ändern** im Abschnitt **System** öffnet direkt darunter die Einrichtung. Such ein Netz oder trage den Namen von Hand ein, gib das Passwort ein und drücke **Speichern und verbinden**. **Abbrechen** schließt die Einrichtung, ohne etwas zu ändern. Die Suche unterbricht beim Spielen kurz den Ton.

Das Radio wechselt sofort in das neue WLAN. Damit ändert sich auch die Adresse der Weboberfläche, die neue findest Du am Radio unter **Info**.

War das Passwort falsch, kehrt das Radio nicht von selbst in das bisherige WLAN zurück. Wähle dann im Menü des Radios **WLAN einrichten**, siehe [Bedienung](USER-GUIDE.de.md#in-ein-anderes-wlan-umziehen).

## Sicherheit

Die Weboberfläche hat kein Passwort. Jeder im selben WLAN kann das Radio bedienen, die Senderliste ändern und ein anderes WLAN einstellen. Die Verbindung ist nicht verschlüsselt.

- Betreib das Radio nur in einem Netz, dessen Benutzern Du vertraust.
- Mach es nicht aus dem Internet erreichbar, richte also keine Portweiterleitung im Router ein.

Änderungen, die eine fremde Webseite in Deinem Browser abschickt, lehnt das Radio ab. Gegen Personen oder Programme im eigenen Netz schützt das nicht.

[Nach oben](#weboberfläche) | [Dokumentation](../README.de.md#dokumentation) | [Bedienung](USER-GUIDE.de.md) | [Fehlerbehebung](TROUBLESHOOTING.de.md)

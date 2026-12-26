# Funktionsprinzip

**Language / Sprache: [English](HOW-IT-WORKS.md) | Deutsch**

[TTGO-Radio](../README.de.md) > [Dokumentation](../README.de.md#dokumentation) > Funktionsprinzip

[Das Problem](#das-problem) | [Überblick](#überblick) | [Antenne](#eine-antenne-für-zwei-funksysteme) | [WLAN](#der-weg-ins-wlan) | [Arbeitsspeicher](#wo-der-arbeitsspeicher-bleibt) | [Weg des Tons](#der-weg-des-tons) | [Stream](#den-stream-holen) | [Bluetooth-Quelle](#das-radio-als-bluetooth-quelle) | [Zwei Takte](#zwei-takte) | [Dekoder](#der-dekoder-nur-bei-bedarf) | [Speicher am Stück](#speicher-am-stück) | [Senderwechsel](#senderwechsel-ohne-aufräumen) | [Funkstörungen](#wenn-die-funkstrecke-stockt) | [Versteckte Reserven](#versteckte-reserven) | [Weboberfläche](#eine-weboberfläche-ohne-extras) | [Anzeige](#eine-anzeige-ohne-bildspeicher) | [https und AAC](#warum-https-und-aac-nicht-gehen) | [Messwerte](#messwerte)

## Das Problem

Ein Internetradio mit Bluetooth-Ausgabe muss vier Dinge gleichzeitig tun:

1. einen MP3-Stream über **WLAN** empfangen, ohne Unterbrechung,
2. die MP3-Daten in Ton **dekodieren**,
3. diesen Ton über **Bluetooth** senden, in gleichmäßigem Takt,
4. nebenbei eine **Weboberfläche**, ein Display und zwei Taster bedienen.

Ein Handy schafft das mühelos, es hat aber auch mehrere Gigabyte Arbeitsspeicher. Der ESP32 auf dem T-Display hat 520 KB. Viele Boards mit diesem Chip tragen zusätzlich einen Speicherbaustein mit mehreren Megabyte (PSRAM). Das T-Display hat keinen.

Die Rechenleistung ist nicht die Schwierigkeit. Beim Spielen beschäftigt der Dekoder etwa ein Fünftel eines der beiden Prozessorkerne, und beide haben mehr als die Hälfte der Zeit nichts zu tun. Der Engpass ist der **Arbeitsspeicher**, und gleich danach die **eine Antenne**, die sich WLAN und Bluetooth teilen müssen. Fast alles auf dieser Seite handelt davon, mit wenig Speicher auszukommen, ohne dass man es hört.

> Im Text sind 1 KB immer 1.024 Byte. **Gemessen** heißt am Board abgelesen. **Gerechnet** heißt aus Größen im Quellcode abgeleitet. Aussagen über das Innere des Bluetooth-Stacks stammen aus dem Quellcode von ESP-IDF 5.5.5, dem Baukasten von Espressif, auf dem das Radio aufbaut.

## Überblick

```mermaid
flowchart TB
    BTN[Zwei Taster] --> CTL
    WEB[Weboberfläche] --> CTL
    KEY[Tasten am Lautsprecher] --> CTL
    CON[Serielle Konsole] --> CTL
    CTL["Steuerung<br>ein Task entscheidet"]
    CTL --> RAD["Radio<br>Stream, Puffer, Dekoder"]
    CTL --> BT["Bluetooth<br>Lautsprecher, Lautstärke"]
    CTL --> NET["WLAN<br>Heimnetz oder Einrichtung"]
    CTL --> UI[Display]
    CTL --> SET["Gespeicherte Werte<br>und Senderliste"]
    RAD -->|Ton| BT
```

Bedienen lässt sich das Radio auf vier Wegen, aber nur eine Stelle ändert seinen Zustand. Taster, Weboberfläche, Lautsprechertasten und Konsole geben nur Nachrichten ab, etwa "nächster Sender" oder "Lautstärke 9". Ein einziger Task, die Steuerung, arbeitet sie nacheinander ab. So können nie zwei Stellen im selben Moment dasselbe ändern, und keine braucht eine eigene Logik.

Die Arbeit ist auf die beiden Prozessorkerne verteilt. WLAN und Bluetooth laufen auf Kern 0. Stream holen, Dekodieren und die Steuerung laufen auf Kern 1.

## Eine Antenne für zwei Funksysteme

WLAN und Bluetooth benutzen beide das Band bei 2,4 GHz. Der ESP32 hat dafür nur ein Funkteil und eine Antenne. Er kann also nicht beide im selben Moment bedienen, sondern schaltet sehr schnell hin und her. Die Zeit verteilt ein Teil der WLAN- und Bluetooth-Bibliotheken von Espressif.

Das hat Folgen:

- **Jede Seite bekommt nur einen Teil der Zeit.** Was in der Zwischenzeit nicht ankommt, muss noch einmal gesendet werden.
- **Eine Störung auf einer Seite trifft auch die andere.** Ist der Kopfhörer am Rand der Reichweite, wiederholt Bluetooth seine Pakete und beansprucht mehr von der Antenne.
- **Eine Suche nach Netzen unterbricht den Ton.** Zum Suchen muss die Antenne auf anderen Kanälen hören. Gemessen lief der Vorrat des Radios bei fünf von fünf Suchen während der Wiedergabe leer, danach ging es von selbst weiter. Das Radio sucht deshalb nur, wenn Du es in der Weboberfläche verlangst.

Diese Grenze kann kein Programm beseitigen. Es kann nur dafür sorgen, dass kurze Lücken überbrückt werden und längere keinen Schaden anrichten.

## Der Weg ins WLAN

Beim Einschalten sieht das Radio nach, ob es ein Netz kennt.

**Kennt es eins**, meldet es sich dort als gewöhnliches Gerät mit dem Namen `ttgo-radio` an. Es sucht alle Kanäle ab und nimmt den Zugangspunkt mit dem stärksten Signal, was in einem Haus mit mehreren Zugangspunkten desselben Namens wichtig ist. Reißt die Verbindung ab, versucht es das Radio nach drei Sekunden wieder, so oft wie nötig. Die Wiedergabe wartet so lange und geht dann von selbst weiter.

**Kennt es keins**, wird es selbst zum Zugangspunkt mit dem Namen **TTGO-Radio**. Der ESP32 kann gleichzeitig Zugangspunkt und Gerät in einem anderen Netz sein, und die Einrichtung braucht beides: Dein Handy bleibt mit dem Radio verbunden, während das Radio nach Netzen sucht und das Passwort ausprobiert.

```mermaid
sequenceDiagram
    participant P as Handy
    participant R as Radio
    participant H as Heimnetz
    P->>R: wählt "TTGO-Radio", öffnet 192.168.4.1
    R->>H: sucht nach Netzen
    R-->>P: Seite mit bis zu 12 Netzen
    P->>R: Netz und Passwort
    R->>H: bis zu drei Versuche der Anmeldung
    alt angemeldet
        H-->>R: Adresse im Heimnetz
        Note over R: zeigt 8 Sekunden lang die Adresse,<br>schließt dann sein eigenes WLAN
    else nicht angemeldet
        Note over R: meldet es auf dem Display,<br>das eigene WLAN bleibt offen
    end
```

Während der Einrichtung spielt nichts, der Speicher für Dekoder und Tonpakete steht also für die beiden Netze bereit. Die Zugangsdaten speichert der WLAN-Treiber von Espressif. Das Radio reicht das Passwort weiter und löscht danach den Puffer, in dem es angekommen ist.

**Tempo gegen Speicher getauscht.** Ein Sender mit 128 kbit/s liefert 16 KB je Sekunde (gerechnet), weit weniger, als WLAN übertragen kann. Der Treiber bekommt deshalb die kleinsten Puffer, die die Dokumentation von Espressif zulässt: vier feste und bis zu acht weitere zum Empfangen, bis zu acht zum Senden. Das Bündeln mehrerer Pakete zu einem großen, das WLAN schnell macht, ist abgeschaltet, ebenso das neuere Netzwerkprotokoll IPv6. Der Programmteil für den Empfang läuft aus dem Flash, weil die 128 KB für schnelle Programmteile nicht für alle Beschleunigungen von WLAN und Bluetooth reichen.

## Wo der Arbeitsspeicher bleibt

520 KB klingen nach genug für ein Radio. Das meiste davon ist aber schon vergeben, bevor die erste Programmzeile des Radios läuft:

| Teil | Größe | Herkunft der Zahl |
|---|---:|---|
| Gesamter Arbeitsspeicher des ESP32 | 520 KB | Datenblatt |
| Zwischenspeicher für Programmcode aus dem Flash | 64 KB | Dokumentation von Espressif |
| Bereich für Programmteile, die nicht aus dem Flash laufen dürfen | 128 KB, davon 123,3 KB belegt | Ausgabe beim Bauen |
| Fester Bereich für die Bluetooth-Hardware | 54,8 KB | Ausgabe beim Bauen |
| Feste Variablen aller Programmteile | 49,4 KB | Ausgabe beim Bauen |
| Kleine Bereiche des Chips und des Betriebssystems | rund 10 KB | als Rest gerechnet |
| **Frei beim Start des Radios** | **213,7 KB** | gemessen |

Danach startet ein Teil nach dem anderen und nimmt sich seinen Anteil. Das ist der Mitschnitt eines Starts:

| Nach diesem Schritt | Frei | Verbrauch des Schritts |
|---|---:|---:|
| Beginn des Programms | 213,7 KB | |
| Tonpuffer und Display | 181,0 KB | 32,7 KB |
| Bluetooth | 137,1 KB | 43,9 KB |
| WLAN | 100,7 KB | 36,4 KB |
| Steuerung, Webserver, Konsole | 83,0 KB | 17,7 KB |

Diese 83 KB müssen für alles reichen, was jetzt noch fehlt: den Dekoder, die Verbindung zum Sender, die Datenpakete, die in beiden Funksystemen unterwegs sind, und jede Anfrage an die Weboberfläche. Beim Spielen sind 27 bis 46 KB frei, meist 39 KB. In kurzen Momenten ist es viel weniger, und diese Momente entscheiden, ob das Radio stabil läuft.

Zum Vergleich: Eine Sekunde fertiger Ton in dem Format, das Bluetooth erwartet, ist 172 KB groß (44.100 Abtastwerte, zwei Kanäle, je zwei Byte). Sie würde nicht einmal in den freien Speicher passen.

## Der Weg des Tons

```mermaid
flowchart TB
    ST[Sender] -->|MP3 über WLAN| NT["Netzwerk-Task<br>Kern 1"]
    NT --> B1[("MP3-Puffer<br>8 KB, 0,5 s")]
    B1 --> DT["Dekoder-Task<br>Kern 1"]
    DT --> B2[("Tonpuffer<br>9 KB, 52 ms")]
    B2 --> BS["Bluetooth-Stack<br>Kern 0"]
    BS -->|Pakete über Funk| SP[Lautsprecher]
```

1. Der **Netzwerk-Task** verbindet sich mit dem Sender, folgt Weiterleitungen, liest Wiedergabelisten und trennt die Musiktitel von den Tondaten. Die MP3-Daten legt er in den ersten Puffer.
2. Der **MP3-Puffer** fasst 8 KB. Bei 128 kbit/s ist das eine halbe Sekunde Musik, bei 192 kbit/s eine Drittelsekunde. Er überbrückt Lücken im WLAN-Empfang.
3. Der **Dekoder-Task** holt die MP3-Daten in kleinen Stücken von 256 Byte ab, macht Ton daraus und rechnet jede Abtastrate von 8 bis 48 kHz auf die 44,1 kHz Stereo um, die über Bluetooth gehen.
4. Der **Tonpuffer** fasst 9 KB. Das sind zwei MP3-Rahmen oder 52 Millisekunden.
5. Der **Bluetooth-Stack** holt den Ton dort ab, komprimiert ihn für die Übertragung neu und sendet ihn.

Die wichtigste Entscheidung ist, wo der Vorrat liegt. Er liegt **vor** dem Dekoder, wo die Musik noch komprimiert ist. Dort belegt eine halbe Sekunde 8 KB. Hinter dem Dekoder wäre dieselbe halbe Sekunde elfmal so groß, rund 86 KB (gerechnet).

Auch diese 8 KB sind das Ergebnis einer Abwägung. Ein Puffer von 16 KB würde eine ganze Sekunde überbrücken. Das wurde ausprobiert: Damit waren nach nicht einmal drei Minuten nur noch 224 Byte Arbeitsspeicher frei, und die Wiedergabe stand. Eine halbe Sekunde Vorrat in einem Radio, das weiterläuft, ist besser als eine ganze in einem, das stehen bleibt.

Nach einem Senderwechsel füllt das Radio zuerst zwei Drittel des MP3-Puffers, bei 128 kbit/s etwa eine Drittelsekunde. Erst dann beginnt der Ton. Das ist das kurze **Lädt...** auf dem Display.

## Den Stream holen

Für das Radio ist ein Sender eine Adresse. Zwischen dieser Adresse und den ersten MP3-Daten liegen ein paar Schritte. Darum kümmert sich ein kleiner Stream-Client, der für dieses Radio geschrieben ist:

1. **Verbinden und abrufen.** Das Radio ruft die Adresse über HTTP ab, so wie ein Browser eine Seite. In einer zusätzlichen Zeile bittet es den Sender, auch die Musiktitel zu schicken. Steht die Verbindung nach 8 Sekunden nicht, gibt es diesen Versuch auf.
2. **Der Spur folgen.** Viele Adressen führen nicht zur Musik, sondern zu einer Weiterleitung oder zu einer Wiedergabeliste (`.m3u`, `.pls`), in der die eigentliche Adresse steht. Das Radio folgt ihnen, bis zu sechs Adressen hintereinander.
3. **Das Format prüfen.** Der Sender nennt die Art seiner Daten vor den Daten selbst. Ist es kein MP3, lehnt das Radio den Sender mit einer Meldung ab, bevor Tondaten in den Puffer kommen.
4. **Die Titel herausnehmen.** Die Musiktitel stecken mitten in der Musik. Am Anfang sagt der Sender, nach wie vielen Byte jeweils ein Titelblock folgt. Das erste Byte des Blocks nennt seine Länge, und meistens ist sie null, weil noch dasselbe Stück läuft. Das Radio muss genau mitzählen. Läge es um ein Byte daneben, landete der Titel im Dekoder und die Musik im Titel.
5. **Die Verpackung entfernen.** Manche Server zerlegen den Stream in Stücke und schreiben vor jedes die Länge. Auch diese Angaben werden herausgenommen.

Das alles kommt mit einem Empfangspuffer von 1 KB aus. Der Netzwerk-Task wartet nie länger als eine halbe Sekunde am Stück auf Daten, dann sieht er nach, ob es einen neuen Auftrag gibt. Kommt 12 Sekunden lang nichts, schließt er die Verbindung und verbindet sich neu. In einem Test mit zehn Sendern der eingebauten Liste begann die Wiedergabe nach 0,9 bis 3,0 Sekunden (gemessen).

## Das Radio als Bluetooth-Quelle

Bluetooth kennt für Musik zwei Rollen. Die **Senke** empfängt und spielt: Lautsprecher, Kopfhörer, Autoradios. Die **Quelle** sendet, und das ist normalerweise ein Handy. Das Radio nimmt den Platz des Handys ein. Das ist mehr als nur die andere Richtung, denn die Quelle ist es, die sucht, anruft, den Ton komprimiert und den Takt hält.

**Suchen und koppeln.** Auf Verlangen sucht das Radio etwa zehn Sekunden lang (aus dem eingestellten Wert gerechnet). Es führt nur Geräte auf, die sich selbst als Audiogeräte beschreiben, höchstens acht. Wählst Du eins aus, tauschen beide Schlüssel aus und erkennen sich von da an wieder. Das Radio hat keine Tastatur und zeigt auch keine Nummer an, deshalb koppelt es ohne Bestätigung. Fragt ein altes Gerät nach einer Nummer, antwortet es mit 0000. Das Radio benutzt nur das klassische Bluetooth. Der Teil für Bluetooth Low Energy wird für Musik nicht gebraucht, sein Speicher wird beim Start zurückgegeben.

**Verbinden.** Der Weg vom Einschalten bis zum ersten Ton:

```mermaid
sequenceDiagram
    participant R as Radio
    participant S as Lautsprecher
    Note over R: 2 Sekunden nach dem Start
    R->>S: Anruf, höchstens 15 Sekunden
    S-->>R: Funkverbindung, dann Tonverbindung
    R->>S: Tonkanal öffnen
    S-->>R: offen
    Note over R,S: 1 Sekunde lang geht Stille hinaus,<br>bis sich die Strecke beruhigt hat
    Note over R: belegt den Dekoder,<br>holt den Sender
    loop etwa alle 30 ms
        R->>S: 2 bis 3 Tonpakete
    end
    S-->>R: Tasten und Lautstärke, jederzeit
```

Nach einem Neustart stand die Verbindung in der Regel nach 6 bis 7 Sekunden (gemessen), nach 21 Sekunden, wenn der erste Anruf ohne Antwort blieb.

**Wer ruft wen an?** Viele Lautsprecher rufen beim Einschalten von sich aus das Gerät an, mit dem sie zuletzt verbunden waren. Ruft das Radio im selben Moment an, können sich die beiden Anrufe gegenseitig blockieren. In einem Fall kam das Radio mehr als vier Minuten lang nicht durch, obwohl der Lautsprecher eingeschaltet war. Wahrscheinlich war ein solcher Zusammenstoß die Ursache, nachgewiesen ist das nicht. Seitdem gelten klare Regeln. Während es selbst anruft, nimmt das Radio keinen Anruf an. Nach einem gescheiterten Versuch bleibt es 8 Sekunden still, damit der Lautsprecher an die Reihe kommt. Ruft der Lautsprecher an, bekommt er 8 Sekunden, um fertig zu werden. Als ein Lautsprecher fünfmal aus- und wieder eingeschaltet wurde, verband er sich jedes Mal von selbst, und der Ton war nach 4 bis 17 Sekunden zurück (gemessen).

**Ein zweites Mal komprimieren.** Bluetooth sendet den fertigen Ton nicht, wie er ist, sondern komprimiert, und das Format, das jeder Bluetooth-Lautsprecher versteht, heißt SBC. Der Bluetooth-Stack komprimiert den Ton deshalb neu, in kleinen Rahmen von 128 Abtastwerten, 344 davon je Sekunde. SBC ist einfacher als MP3 und braucht dafür mehr Daten: Der Quellcode von ESP-IDF zielt auf 328 kbit/s, zweieinhalbmal so viel wie ein MP3-Stream mit 128 kbit/s. Diese Zahl stammt aus dem Quellcode und ist am Board nicht gemessen. Die eine Antenne hat also jede Sekunde Musik zweimal in der Hand, klein auf dem Weg hinein und größer auf dem Weg hinaus.

**Lautstärke und Tasten.** Neben dem Ton gibt es einen zweiten Kanal zum Steuern. Lässt der Lautsprecher es zu, stellt das Radio direkt dessen Lautstärke und sendet den Ton mit vollem Pegel. Dazu verteilt es seine 20 Stufen auf den Bereich von 0 bis 127, den Bluetooth benutzt. Darauf verlässt es sich erst, wenn der Lautsprecher eine Lautstärke bestätigt hat. Bleibt die Bestätigung auch nach drei Versuchen aus, macht das Radio den Ton selbst leiser. Verstellst Du die Lautstärke am Lautsprecher, übernimmt das Radio sie. Die Tasten für Start, Pause, Stopp, vor und zurück kommen als Nachrichten bei der Steuerung an, genau wie die beiden Taster.

## Zwei Takte

Der Sender schickt seine Musik im Takt seiner eigenen Uhr. Bluetooth nimmt den Ton im Takt einer anderen ab: Etwa alle 30 Millisekunden holt der Stack das nächste Stück, 176.400 Byte in jeder Sekunde. Die beiden Uhren wissen nichts voneinander. Wer gibt also das Tempo vor?

**Bluetooth.** Die Kette wird von hinten gezogen, nicht von vorn geschoben:

- Der Bluetooth-Stack holt Ton aus dem Tonpuffer, wenn er ihn braucht. Die Funktion dafür wartet nie. Fehlt etwas, liefert sie Stille, und das Radio zählt eine Lücke. Warten würde den ganzen Bluetooth-Stack aufhalten.
- Ist im Tonpuffer Platz, arbeitet der Dekoder-Task weiter. Ist er voll, wartet der Task.
- Ist im MP3-Puffer Platz, arbeitet der Netzwerk-Task weiter. Ist er voll, liest der Task nicht mehr aus dem Netz.
- Dann füllt sich das Empfangsfenster der Verbindung, 5.760 Byte groß, und das Netzwerkprotokoll TCP sagt dem Sender, dass er warten soll.

So wandert das Tempo von Bluetooth durch alle Stufen zurück bis zum Sender, ohne dass irgendein Teil die Zeit messen oder eine Geschwindigkeit nachregeln muss. Das Radio hält nie mehr Daten, als in seine Puffer passen.

In der anderen Richtung hilft der Vorrat. Kommen 300 Millisekunden lang keine Daten, hält das Radio den Ton an, sammelt wieder zwei Drittel des Puffers und macht weiter. In den längsten mitgeschnittenen Tests, 24 und 40 Minuten mit je einem Sender, war das kein einziges Mal nötig.

## Der Dekoder nur bei Bedarf

MP3 teilt Musik in Rahmen von 1.152 Abtastwerten je Kanal. Bei 44,1 kHz sind das 26 Millisekunden. Der Dekoder Helix nimmt einen Rahmen nach dem anderen und berechnet daraus den Ton, nur mit ganzen Zahlen. Danach bringt das Radio alles in dieselbe Form: Aus Mono wird Stereo, und andere Abtastraten werden auf 44,1 kHz umgerechnet. Im selben Durchgang merkt es sich den lautesten Wert für die Pegelanzeige und macht den Ton leiser, falls der Lautsprecher das nicht selbst kann.

Der MP3-Dekoder ist der größte einzelne Verbraucher von Arbeitsspeicher: 30.472 Byte, knapp 30 KB (gerechnet). Er wird nur belegt, solange etwas spielt. Ist die Wiedergabe angehalten, sind rund 79 KB frei, beim Spielen meist 39 KB.

Interessant wird es, wenn ein Sender ausfällt. Das Radio versucht es dann erneut, zuerst nach einer halben Sekunde, später nach 2, 5 und 15 Sekunden. Bei kurzen Wartezeiten bis zwei Sekunden bleibt der Dekoder stehen, damit es sofort weitergehen kann. Bei längeren wird sein Speicher freigegeben. Nach einem Sender, der abgelehnt wurde, weil er kein MP3 schickt, macht das gemessen den Unterschied zwischen 41.108 und 72.676 freien Byte.

## Speicher am Stück

Die Summe des freien Speichers ist nur die halbe Wahrheit. Ein Speicherblock muss **am Stück** frei sein. Schon beim Start besteht der freie Speicher des ESP32 aus fünf getrennten Bereichen von 7, 14, 16, 87 und 111 KB. Im Betrieb werden ständig Teile belegt und wieder freigegeben. Das hinterlässt Löcher, wie auf einem Parkplatz, auf dem insgesamt Platz für drei Autos ist, aber nicht für einen Bus.

Auf diese Stücke kommt es an:

| Wofür | Größe am Stück | Herkunft der Zahl |
|---|---:|---|
| MP3-Puffer und Tonpuffer | 8 und 9 KB | Quellcode |
| größter Teil des Dekoders | 8.708 Byte | gerechnet |
| ein Tonpaket für Bluetooth | 4.112 Byte | Quellcode des IDF |
| ein Empfangspuffer für WLAN | 1.696 Byte | gemessen |
| Verschlüsselung für https | 13,3 bis 14,5 KB | gemessen |

In einer Phase mit gestörtem Funk waren insgesamt 13 KB frei, das größte Stück maß aber nur 3,4 bis 6,8 KB. In 20 Fällen bekam der Bluetooth-Stack die 4 KB für sein nächstes Paket nicht, obwohl dreimal so viel frei war.

Das Radio hält sich deshalb an ein paar Regeln:

- **Große Puffer zuerst.** Sie werden einmal beim Start belegt, vor Bluetooth und WLAN, und ändern ihre Größe nie.
- **Keine Speicheranforderung auf dem Weg des Tons.** Spielt ein Sender erst einmal, arbeiten Netzwerk-Task, Dekoder und Bluetooth-Anbindung mit dem, was sie schon haben.
- **Der Dekoder wartet auf Ruhe.** Direkt nach dem Öffnen der Verbindung zum Lautsprecher stauen sich kurz die Pakete. Wurde in diesem Moment der Dekoder belegt, fiel der freie Speicher auf 2 KB. Heute beginnt die Wiedergabe eine Sekunde später. Zusammen mit der Bremse, die weiter unten beschrieben ist, blieben in vier Starts mindestens 10,8 KB frei.

## Senderwechsel ohne Aufräumen

Beim Senderwechsel sind vier Dinge in Bewegung: Eine Netzwerkverbindung ist offen, Daten sind unterwegs, der Dekoder steckt mitten in einem Rahmen, und Bluetooth holt weiter Ton ab. Naheliegend wäre, beide Tasks zu beenden und neue zu starten. Das ist riskant. Ein Task, der von außen beendet wird, lässt liegen, was er gerade in der Hand hatte: Speicher, eine offene Verbindung, eine Sperre, die niemand mehr öffnet.

Das Radio benutzt stattdessen **Generationen**. Jeder Auftrag hat eine Nummer.

```mermaid
sequenceDiagram
    participant C as Steuerung
    participant N as Netzwerk-Task
    participant D as Dekoder-Task
    C->>N: neue Adresse, Auftrag 8
    Note over N: arbeitete an Auftrag 7,<br>schließt seine Verbindung selbst
    N->>D: MP3-Puffer leeren, neu beginnen
    D-->>N: erledigt
    Note over N: verbindet sich mit dem neuen Sender
    N->>D: MP3-Daten durch den Puffer
```

Die Steuerung legt nur die neue Adresse ab und erhöht die Nummer. Sie wartet nicht. Der Netzwerk-Task vergleicht bei jedem Schritt seine Nummer mit der aktuellen. Weichen sie voneinander ab, ist seine Arbeit überholt. Er beendet die Verbindung selbst und ordentlich, lässt den Dekoder-Task den Puffer leeren und beginnt mit der neuen Adresse. Beide Tasks leben vom Einschalten bis zum Ausschalten. Keiner von beiden wird je gelöscht, also kann auch nichts liegen bleiben.

Das klappt auch, wenn Du zehnmal schnell drückst. Es zählt nur die letzte Nummer.

## Wenn die Funkstrecke stockt

Der schwerste Fall ist nicht der Start und nicht der Senderwechsel, sondern ein Gang durchs Haus mit dem Kopfhörer auf den Ohren. Das Bluetooth-Signal wird schwächer, Pakete müssen wiederholt werden, und irgendwann kommt nichts mehr durch. Der Sender schickt derweil weiter.

**Was den Speicher füllt.** Der Bluetooth-Stack erzeugt Pakete in festem Takt, ob sie durchkommen oder nicht. Für jedes fordert er 4.112 Byte an, obwohl höchstens 1.008 Byte Inhalt hineinpassen. Werden die Pakete nicht gesendet, stellt er sie in eine Schlange, bis zu 27 Stück. Das wären 108 KB, mehr als frei ist. Dazu kommen die Empfangspuffer des WLANs, bis zu acht zu je 1.696 Byte, zusammen 13,3 KB. Ein Mitschnitt jedes einzelnen Speicherblocks auf einem solchen Gang hat gezeigt, dass diese beiden und ein paar Blöcke des Netzwerks den gesamten Zuwachs ausmachen.

**Die Bremse.** Jedes Mal, wenn der Bluetooth-Stack Ton haben will, prüft das Radio zuerst zwei Dinge:

- Liegen schon mehr als drei Tonpakete im Speicher?
- Sind weniger als 12 KB Arbeitsspeicher frei?

Trifft eines davon zu, liefert es nichts. Der Stack erzeugt dann in diesem Takt kein Paket und gibt den dafür belegten Speicher sofort zurück. Seine Schlange wächst nicht weiter. Wie viele Pakete er gerade hält, verrät der Stack nicht. Das Radio zählt sie selbst: Es beobachtet alle Speicheranforderungen und erkennt die Pakete an ihrer Größe von 4.112 Byte.

Die Grenze von drei ist gemessen, nicht geraten. Im Normalbetrieb sind alle 30 Millisekunden etwa zehn kleine Tonrahmen fällig, das sind zwei bis drei Pakete. Mit einer Grenze von zwei holte der Stack nur 333-mal statt 344-mal je Sekunde Ton ab. Das sind drei Prozent weniger als Echtzeit, der Ton hätte also regelmäßig ausgesetzt.

**Was es gebracht hat.** Kleinster freier Arbeitsspeicher, während ein Kopfhörer in den Keller und zurück getragen wurde, gemessen bei drei Gelegenheiten:

| Stand | Kleinster freier Speicher |
|---|---:|
| Bremse nur nach freiem Speicher | 2,9 KB |
| zusätzlich die Grenze von drei Paketen | 4,3 KB |
| zusätzlich die Einsparungen aus dem nächsten Abschnitt | 15,1 KB |

Während der Stockung fehlt der Ton, daran kann kein Programm etwas ändern. Das Radio stürzt aber nicht ab, hält in den meisten Fällen die Verbindung und spielt weiter, sobald die Strecke wieder steht.

## Versteckte Reserven

### Der langsame Speicher für den Schlaf

Der ESP32 hat weitere 8 KB Speicher, die in den 520 KB nicht vorkommen. Sie gehören zur Uhreneinheit (RTC) und sind dafür gedacht, ein paar Werte zu halten, während der Chip schläft. Das Radio schläft nie, also ist dieser Bereich frei. Er ist aber langsam: Ein Zugriff dauert etwa 0,7 Mikrosekunden, 171 Prozessortakte, wo normaler Speicher wenige braucht.

Für Tondaten käme das nicht in Frage. Bei Texten spielt es keine Rolle. Sendernamen, Musiktitel, Adressen, die Listen der Bluetooth-Geräte, der Inhalt der Anzeige und der Antwortpuffer des Webservers liegen deshalb dort. Belegt sind 8.064 von 8.168 Byte. Im normalen Speicher hat das etwa 5 KB dauerhaft frei gemacht und beim Spielen, gerechnet, weitere 2,5 KB. Der Preis: Der Aufbau des Bilds dauert im Mittel 1,5 bis 2,6 statt 1,0 bis 1,9 Millisekunden.

### Die Senderliste bleibt im Flash

70 Sender mit Name, Kurzname und Adresse können fast 24 KB belegen. Eine frühere Fassung lud die Liste in den Arbeitsspeicher, und zum Speichern brauchte sie eine zweite Kopie. Heute bleibt die Liste, wo sie gespeichert ist. Der ESP32 kann einen Teil des Flashs so einblenden, als wäre er Arbeitsspeicher, und das Radio liest Namen und Adressen direkt von dort. Die Liste belegt überhaupt keinen Arbeitsspeicher.

Heikler ist das Speichern, denn Flash lässt sich nur in Blöcken von 4 KB löschen, und dabei stehen beide Prozessorkerne etwa 50 Millisekunden still. Das Radio geht so vor:

- Es ist Platz für zwei vollständige Listen. Die neue kommt immer auf den freien Platz, Zeile für Zeile durch einen kleinen Puffer von 512 Byte.
- Der Kopf mit einer Prüfsumme kommt zuletzt. Bis dahin gilt die alte Liste. Fällt dazwischen der Strom aus, ist nichts verloren.
- Nach jedem gelöschten Block macht das Radio 100 Millisekunden Pause, damit der Ton aufholen kann. Das Ändern eines einzelnen Senders verursachte in sechs Versuchen keine Lücke. Bei der größtmöglichen Liste wurden bis zu 45 kurze Lücken gezählt.

## Eine Weboberfläche ohne Extras

Die Weboberfläche ist eine einzige Seite von 47 KB ohne externe Dateien. Sie steckt im Programm im Flash und wird direkt von dort gesendet. Was der Browser erledigen kann, erledigt der Browser: sortieren, suchen, übersetzen, eine eingelesene Datei prüfen und die Exportdatei erzeugen.

Üblicherweise tauscht eine solche Oberfläche Daten im Format JSON aus, mit einer Bibliothek, die erst die ganze Antwort im Speicher aufbaut. Das Radio schreibt seine kurzen Antworten direkt in einen Puffer von 1,5 KB, den sich alle Anfragen teilen. Was länger ist, liegt nie als Ganzes im Arbeitsspeicher: Die Seite und die Senderliste gehen direkt aus dem Flash ins Netz, und eine importierte Liste wird Stück für Stück ins Flash geschrieben, so wie sie ankommt.

### Vom Klick zum Ton

Ein Klick auf **nächster Sender** schickt dem Radio einen kurzen Befehl. Der Webserver führt ihn nicht selbst aus. Er reicht ihn als Nachricht an die Steuerung weiter, so wie es auch die Taster tun, und antwortet sofort. Danach fragt die Seite nach dem Zustand des Radios, 150 Millisekunden nach einem Klick und sonst alle zwei Sekunden. Deshalb zeigt sie auch, was am Gerät oder am Lautsprecher verändert wurde. Die Pfade und Befehle stehen unter [Entwicklung](DEVELOPMENT.de.md#schnittstelle-der-weboberfläche), auch eigene Programme können sie benutzen.

### Mehrere Besucher gleichzeitig

Der Webserver ist ein einziger Task, der eine Anfrage nach der anderen beantwortet und höchstens drei Verbindungen offen hält. Kommt eine vierte dazu, schließt er die, die am längsten unbenutzt war. Das ist weniger bequem als bei einem großen Server, begrenzt aber, was ein Besucher kosten kann. Jede Verbindung kann bis zu 5.760 Byte festhalten, die gesendet, aber noch nicht bestätigt sind, bei drei Verbindungen sind das 17 KB (gerechnet). Mehrere gleichzeitige Anfragen sind deshalb trotzdem der anspruchsvollste Fall im Alltag: Sie drückten den freien Speicher auf 8,1 KB.

Auch ein zu langsamer Besucher darf die anderen nicht endlos aufhalten. Der Server wartet höchstens 30 Sekunden, bis der Inhalt einer Anfrage vollständig da ist. In einem Test mit einer Anfrage, die nur tröpfelte, gab er nach dieser Zeit auf und antwortete danach wieder.

### Wer etwas ändern darf

Die Weboberfläche hat kein Passwort, jeder im Heimnetz kann das Radio also bedienen. Eines ist trotzdem gesperrt. Ohne Schutz könnte jede Webseite aus dem Internet, die in Deinem Browser offen ist, heimlich Befehle an das Radio schicken. Der Browser gibt bei jeder Änderung an, von welcher Seite sie kommt. Das Radio vergleicht das mit seiner eigenen Adresse und lehnt fremde Seiten ab.

Bearbeiten zwei Leute gleichzeitig die Senderliste, überschreibt der langsamere nicht den schnelleren. Jeder Stand der Liste hat eine Nummer. Ist die Nummer einer Änderung veraltet, lehnt das Radio sie ab, und die Seite bietet an, die Liste neu zu laden.

## Eine Anzeige ohne Bildspeicher

Ein vollständiges Bild des Displays hat 240 x 135 Pixel zu je 2 Byte, das sind 63,3 KB (gerechnet). Üblich ist, ein solches Bild im Arbeitsspeicher zu halten und als Ganzes zu übertragen. Hier würde es drei Viertel dessen belegen, was nach dem Start übrig ist.

Das Radio hat nur einen Streifen von vier Zeilen, 1.920 Byte. Jedes Feld zeichnet es Streifen für Streifen, Hintergrund und Text in einem Zug, und schickt jeden Streifen sofort zum Display. Für jeden Bereich merkt es sich eine Prüfsumme dessen, was zuletzt gezeichnet wurde. Hat sich nichts geändert, wird nichts übertragen. Ändert sich der Musiktitel, wird nur die Titelzeile neu gezeichnet. Auch deshalb gibt es auf dem Display keine Animationen. Nur die Pegelanzeige bewegt sich, und dort werden nur die Striche gezeichnet, die sich ändern.

**Das Bildschirmfoto** hat dasselbe Problem umgekehrt: Es gibt kein Bild im Arbeitsspeicher, das man verschicken könnte. Das Radio liest es deshalb aus dem Display selbst zurück, dessen Steuerchip einen eigenen Bildspeicher hat. Es holt je drei Zeilen und schickt sie weiter an den Browser, der daraus eine PNG-Datei macht. Zwischen den Blöcken achtet das Radio auf den freien Speicher und wartet, wenn er knapp wird, denn der Ton hat Vorrang. Das Bild zeigt also nicht, was das Programm zeichnen wollte, sondern was wirklich auf dem Display steht.

## Warum https und AAC nicht gehen

**https** ist eingebaut, aber unzuverlässig. Bei einer verschlüsselten Verbindung muss das Radio die Daten in vollständigen verschlüsselten Einheiten empfangen, bevor es sie lesen kann. Beim Spielen braucht es dafür immer wieder einen Block von 13,3 bis 14,5 KB am Stück. Selbst wenn insgesamt so viel frei ist, dann oft nicht am Stück. In einem Test mit einem Sender begann der Ton nach 5,4 Sekunden und brach dann alle paar Sekunden ab. Bei sechs solchen Sendern nacheinander begannen fünf zu spielen, der freie Speicher fiel auf 3,7 KB, und das Radio verlor kurz das WLAN.

Das Radio lehnt solche Sender nicht ab, Freude machen sie aber nicht. In der eingebauten Liste hat nur einer eine Adresse mit https. Viele Sender sind auch unter `http://` zu erreichen.

**AAC** bräuchte einen zweiten Dekoder. In diesem Chip müsste er sich den Platz mit Netzwerk und Bluetooth teilen, und ein AAC-Dekoder braucht mehr Speicher als der MP3-Dekoder, der schon 30 KB belegt. Deshalb ist er nicht eingebaut. Das ist eine Einschätzung und keine Messung, ein AAC-Dekoder wurde auf diesem Board nicht ausprobiert. Das Radio lehnt solche Sender mit einer klaren Meldung ab, statt stumm zu bleiben.

## Messwerte

Alle Werte stammen vom Board, beim Spielen von Sendern mit 128 kbit/s, wenn nichts anderes dabeisteht. Es sind einzelne Messungen mit einem Lautsprecher und einem Kopfhörer, sie schwanken mit Sender, Empfang und Gerät.

| Zustand | Frei | Kleinster Wert |
|---|---:|---:|
| WLAN-Einrichtung, keine Wiedergabe | 70 bis 73 KB | 56 KB |
| Wiedergabe angehalten | 79,5 KB | nicht gemessen |
| Wiedergabe, erste Minuten nach dem Start | 27 bis 46 KB, meist 39 KB | 23,1 KB |
| Wiedergabe über 12 Minuten mit 16 Senderwechseln | 27 bis 46 KB, meist 39 KB | 9,3 KB |
| Laden der Weboberfläche beim Spielen | nicht gemessen | 12,3 bis 17,3 KB |
| Mehrere Anfragen an die Weboberfläche gleichzeitig | nicht gemessen | 8,1 KB |
| Bildschirmfoto beim Spielen | nicht gemessen | 13,5 KB |
| Stockende Bluetooth-Strecke über 63 Sekunden | 20 bis 43 KB | 15,1 KB |
| Sechs https-Sender nacheinander | nicht gemessen | 3,7 KB |

Die Zeilen stammen von verschiedenen Tagen und Ständen der Firmware. Die kleinsten Werte lassen sich deshalb nur grob miteinander vergleichen.

| Task | Anteil an einem Prozessorkern beim Spielen |
|---|---:|
| Dekoder | 19 % |
| Bluetooth-Stack, zwei Tasks | 12 % und 7 % |
| WLAN | 8 % |
| Steuerung der Bluetooth-Hardware | 6 % |
| Leerlauf, Kern 0 | 59 % |
| Leerlauf, Kern 1 | 74 % |

Die aktuellen Werte kannst Du auf der [seriellen Konsole](DEVELOPMENT.de.md#serielle-konsole) selbst ablesen: `s` zeigt den Speicher, `t` die Tasks.

[Nach oben](#funktionsprinzip) | [Dokumentation](../README.de.md#dokumentation) | [Entwicklung](DEVELOPMENT.de.md) | [Fehlerbehebung](TROUBLESHOOTING.de.md)

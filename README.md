# Digitales Schachbrett (ESP32, Lichess)

Das Brett erkennt mit 64 Reed-Schaltern, auf welchen Feldern Figuren stehen, zeigt mit 64 LEDs, was du am Brett tun musst, und spielt über die Lichess-Board-API echte Partien.

## Überblick

- **Eingabe:** Jede Figur hat einen Magneten. Der Reed-Schalter unter dem Feld schließt, wenn eine Figur darübersteht. Der ESP32 liest alle 64 Felder laufend aus.
- **Anzeige am Brett:** Die LEDs zeigen, wo eine Figur hinmuss, was weg muss und wo der letzte Zug war.
- **Anzeige am Handy:** Der ESP32 hat eine eigene Webseite mit Brett, Uhr, Gegner, Partieliste und Meldungen. Ein altes iPhone neben dem Brett reicht als Display.
- **Partie wählen:** Laufende Lichess-Partien, eine neue Partie gegen die Maschine oder eine Herausforderung an einen Spieler per Name.
- **Bestätigen:** Ein Taster am Brett bestätigt die Aufstellung und sendet deinen Zug.

Zwei Dinge solltest du wissen: Das Brett erkennt nur, ob ein Feld besetzt ist, nicht welche Figur dort steht. Und Lichess erlaubt über die Board-API nur Rapid, Classical und Fernschach, kein Bullet und kein Blitz aus der Spielersuche.

## Projektinhalt

- `schaltplan/`: Blatt 1 (System) und Blatt 2 (8x8-Matrix) als PNG und PDF
- `firmware/schachbrett/`: Arduino-Projekt (`schachbrett.ino`, `config.h`, `chess.h`, `web_ui.h`)
- `firmware/led_test/` und `firmware/matrix_test/`: Testprogramme
- `3d/`: STL-Dateien und `build_parts.py` (alle Maße oben im Skript einstellbar)
- `Fotos/`: Baufotos (Aufbau mit Schablone, Verkabelung, geschliffene Glasplatte, fertiges Brett)

## Einmalig einrichten

Diese Schritte machst du nur beim ersten Mal. Danach schaltest du das Brett nur noch ein.

1. **Lichess-Konto anlegen.** Auf lichess.org registrieren, E-Mail und Passwort selbst eintragen und die Bestätigungsmail anklicken. Das Konto ist kostenlos.
2. **Token erstellen.** Auf lichess.org/account/oauth/token ein neues Token anlegen. Haken bei "Play games with the board API" und bei "Create, accept, decline challenges". Das Token beginnt mit `lip_` und ist wie ein Passwort: nicht weitergeben.
3. **`config.h` anlegen und ausfüllen.** Im Ordner `firmware/schachbrett` die Datei `config.example.h` nach `config.h` kopieren und WLAN-Name (nur 2,4 GHz), WLAN-Passwort und Token eintragen. Bei `OTA_PASSWORD` kommt ein selbst gewähltes Passwort für den Upload per WLAN, oder `""` für keines.
4. **Arduino-IDE vorbereiten.** Board "ESP32 Dev Module". Bibliotheken installieren: Adafruit NeoPixel, U8g2 und ArduinoJson in Version 7.
5. **Erster Upload per USB.** ESP32 per Datenkabel anschließen, den seriellen USB-Port wählen, Upload Speed 115200. Beim "Connecting…" die BOOT-Taste halten. Klappt es nicht, die Drähte an D2 und D5 kurz abziehen.
6. **Adresse ablesen.** Seriellen Monitor mit 115200 Baud öffnen, EN-Taste drücken. Dort steht die IP, zum Beispiel `http://192.168.0.42`. Diese Adresse am Handy oder iPhone im selben WLAN öffnen und als Lesezeichen oder auf den Home-Bildschirm legen.
7. **Spätere Uploads per WLAN.** In der IDE unter Werkzeuge, Port den Netzwerk-Port `schachbrett` wählen und hochladen. Die IDE fragt nach dem OTA-Passwort aus der `config.h`.

Strom kommt von einem 5-V-Netzteil mit mindestens 3 A. Alle Massen (GND) von Netzteil, ESP32 und LED-Kette sind verbunden. Das Netzteil läuft über einen Schalter, das ist dein Ein-Aus-Knopf.

Bevor du die Hauptfirmware nutzt, helfen zwei Testprogramme: `led_test` lässt eine weiße LED durch alle 64 Felder wandern, `matrix_test` färbt auf einer Testseite gedrückte Felder grün.

## Eine Partie spielen

Eine Partie läuft immer in drei Phasen: wählen, aufstellen und bestätigen, spielen.

1. **Einschalten.** Netzteil einschalten. Nach der LED-Animation verbindet sich das Brett mit dem WLAN. Öffne dann die Seite des Bretts am Handy oder iPhone.
2. **Partie wählen.** Es gibt drei Wege:
    - Eine laufende Lichess-Partie aus der Liste antippen.
    - Eine neue Partie gegen die Maschine: Stufe 1 bis 8, Zeit, Farbe. Mit "ohne Uhr" läuft sie ohne Zeitlimit.
    - Gegner suchen: Lichess-Namen eintragen, Zeit wählen. Das Brett sendet die Herausforderung. Die Partie startet, sobald der Gegner sie annimmt, das Brett wartet bis zu zwei Minuten.
3. **Aufstellen.** Das Brett lädt die Stellung. Stelle die Figuren so, wie die LEDs es zeigen (Farben im nächsten Abschnitt). Die Seite zeigt zusätzlich, welche Figurenart auf welches Feld gehört, denn die LEDs zeigen nur belegt oder leer.
4. **Bestätigen.** Wenn alles steht, drückst du den Taster. Stimmt die Aufstellung noch nicht, meldet die Seite das. Stimmt sie, beginnt die Partie mit "Viel Erfolg!".
5. **Dein Zug.** Ziehe die Figur und drücke den Taster. Das Brett prüft, ob die Stellung zu genau einem legalen Zug passt, und sendet ihn an Lichess. Bei Schlagen nimmst du die geschlagene Figur vom Brett, bei Rochade bewegst du König und Turm.
6. **Zug des Gegners.** Die LEDs zeigen, was du nachziehen musst. Das Brett erkennt selbst, wenn die Stellung stimmt, du drückst nichts. Der letzte Zug leuchtet gelb.
7. **Ende.** Bei Matt, Aufgabe, Remis oder Zeit pulsiert das ganze Brett. Mit dem Taster verlässt du die Partie. Aufgeben kannst du auf der Seite mit "Aufgeben".

Hast du einen Zug falsch gemacht und das Brett meldet "Ungültig", stelle die Figur zurück. Das Brett sendet erst, wenn die Stellung zu einem legalen Zug passt.

### Grenzen

- Nur Standardschach.
- Bauernumwandlung: immer in die Dame.
- Das Brett erkennt nur "belegt" oder "frei". Die Software rechnet die Stellung mit.
- Die Board-API erlaubt Rapid, Classical und Fernschach. Blitz geht nur bei direkten Herausforderungen und gegen die Maschine.
- Die Webseite hat keine Anmeldung: Jeder im WLAN kann sie bedienen.
- Das Token steht im Klartext im Sketch beziehungsweise in der `config.h`.

## LED-Farben

| Anzeige | Bedeutung |
| --- | --- |
| Blau | Hier muss eine Figur stehen. |
| Rot, blinkend | Hier steht eine Figur, die weg muss. |
| Schwach grün | Beim Aufstellen: Das Feld stimmt schon. |
| Gelb | Start und Ziel des letzten Zugs. |
| Königsfeld blinkt rot | Dein König steht im Schach. |
| Königsfeld dauerhaft hellrot | Matt. Das Brett pulsiert dazu in der Ergebnisfarbe. |
| Ganzes Brett pulsiert grün, rot oder gelb | Partie vorbei: gewonnen, verloren oder Remis. |
| Wanderndes blaues Licht | Die Partie wird geladen. |
| Schwach weiß | Ruhezustand: gemessene Figuren, keine Partie aktiv. |

## Wenn etwas nicht geht

| Problem | Ursache und Lösung |
| --- | --- |
| Ein einzelnes Feld reagiert nicht | Diode falsch herum (Ring muss zur Zahl-Leitung zeigen), kalte Lötstelle oder Magnet zu schwach. Mit Diodentest messen: Plus an der Buchstaben-Leitung, Minus an der Zahl-Leitung, Magnet am Reed. In der Gegenrichtung darf nichts durchgehen. |
| Eine ganze Linie reagiert nicht | Zuleitung zum ESP32 unterbrochen oder auf den falschen Pin gelötet. |
| Alle Felder in g oder h unsicher | Der externe 10k-Pull-up nach 3V3 an GPIO35 und GPIO34 fehlt. |
| LEDs leuchten am falschen Feld | Einstellungen zur LED-Kette in der `config.h` prüfen: `LED_START_TOP`, `LED_START_LEFT`, `LED_COLUMNWISE`, `LED_SERPENTINE` und `BOARD_RANK1_TOP`. Mit `led_test` prüfen. |
| Seite nicht erreichbar | Handy im selben WLAN? Das WLAN muss 2,4 GHz haben. IP im seriellen Monitor prüfen. |
| Upload: Authentication Failed | OTA-Passwort stimmt nicht oder falsches Gerät. Einmal per USB hochladen. |
| Upload per USB schlägt fehl | Upload Speed 115200, BOOT-Taste halten, Datenkabel nutzen, Drähte an D2 und D5 abziehen. |
| Lichess meldet HTTP 401 oder 403 | Token falsch oder ohne die Rechte "board play" und "challenge write". Neues Token anlegen. |
| Zug wird nicht gesendet | Erst den Zug des Gegners nachziehen. Wenn die Stellung zu keinem legalen Zug passt, meldet das Brett "Ungültig". |
| Partie fehlt in der Liste | Die Board-API zeigt nur Standardschach in Rapid, Classical oder Fernschach. |
| Brett startet nicht | Beim Einschalten dürfen D2, D5 und D15 nicht auf LOW gezogen sein. |

Steht der Fehler nicht hier, nimm `matrix_test` und drücke das Feld mit dem Magneten. Wird es auf der Testseite grün, ist die Hardware in Ordnung und der Fehler liegt in der Firmware oder bei Lichess.

## Bau: Kacheln, Figuren, Holz und Glas

### Kacheln (3D-Druck)

Aktueller Stand der Kachel: ein einfacher Quader mit 27,5 x 27,5 x 8,5 mm und Lichtbox, ohne Schwalbenschwänze, Zungen oder Kabelrinnen. Boden 4,5 mm plus Lichtbox 4 mm, etwa 3,6 cm³ pro Kachel, stützenfrei druckbar.

- Alle Bauteile liegen von oben sichtbar in Taschen. Die Beinchen von Reed und Diode gehen durch kleine Löcher nach unten und werden dort verlötet.
- Die LED-Platine kommt von unten in die runde Tasche (Kabel von hinten an die Pads löten: 5V, GND, Din, Dout).
- Reed mittig und diagonal in seiner Tasche, Diode parallel dazu. Diodenloch 4,2 x 8,4 mm, Reed-Loch 17,8 mm lang, LED-Tasche 12,2 mm.
- Der Diodenring (Kathode) zeigt immer zur Zahl-Leitung.
- Die Lichtbox hält das Licht im eigenen Feld, die Glasplatte liegt auf den Wänden. Box innen weiß drucken oder weiß streichen, dann ist das Licht gleichmäßiger.
- Drucken: PLA, 0,2 bis 0,3 mm Schichthöhe, 2 bis 3 Wände, Füllung 0 bis 10 %, keine Stützen. Matt-PLA in Weiß oder Schwarz.
- **Zuerst `testfeld_2x2.stl` drucken** (Passung, Reed-Abstand, Magnetstärke). Auch mit leicht verschobener Figur testen.
- Dateien: `kachel.stl` (einzelne Kachel), `testfeld_2x2.stl` (4 Kacheln), `brett_8x8.stl` (alle 64 Kacheln, 220 x 220 mm).
- **Anycubic i3 Mega** (Bauraum etwa 210 x 210 mm): Das 8x8-Brett passt nicht auf die Platte. Drucke `brett_viertel_4x4.stl` (110 x 110 mm) viermal und klebe die vier gleichen Viertel zusammen.
- Das Bedienmodul im Skript ist noch auf alte Kacheln mit Zungen ausgelegt und passt nicht mehr. Das Taster- und Netzteil-Gehäuse folgt später.

Ein flach liegender Reed schaltet direkt unter der Magnetmitte schwächer als am Rand. Mit 14 mm Länge sollte er trotzdem sicher schalten. Reicht es nicht, den Reed etwa 3 mm aus der Mitte schieben (`C_REED` im Skript).

### Figuren

`figur_*.stl`: Sockel 24 mm, Magnettasche für 10 x 2 mm Magnete. Von unten mit Sekundenkleber oder Epoxid einkleben, **alle Magnete gleich herum**. Weiß und Schwarz in zwei Farben drucken, aufrecht auf dem Sockel, Füllung 10 bis 15 %. Der Springer ist stark vereinfacht.

Abstand Magnet zum Reed: Glas 4 mm plus Sockelboden der Figur (etwa 1,2 mm). Schalten Felder nicht sicher, hilft ein Reed näher an der Oberseite, ein dickerer Magnet oder eine dünnere Glasplatte.

### Holz und Glas

- Spielfläche 220 x 220 mm (8 x 27,5 mm). Holzrahmen innen 220,5 mm, außen frei.
- Glas 4 mm, 220 x 220 mm: helle Felder milchig (Mattfolie oder Sandstrahlen, Unterseite), dunkle Felder klar, Raster 27,5 mm.
- Die Kacheln liegen auf einer Holz-Bodenplatte, das Glas direkt auf den Kacheln. Durch klares Glas sieht man Reed, Diode und LED-Platine, deshalb saubere Lötstellen und gleich lange, gekürzte Beinchen.

### Wichtig vor dem Löten

Alle 64 Reed-Schalter vorher einzeln mit Magnet testen. Nach jeder Reihe die Matrix mit `matrix_test` prüfen. Erst eine Reihe fertig verlöten und testen, dann die nächste.

## Referenz: Pins und Verdrahtung

Diese Belegung gilt für die `config.h` mit `SWAP_AXES = true` und `BOARD_RANK1_TOP = false` (Weiß sitzt unten, a1 unten links).

| Funktion | Pins |
| --- | --- |
| Buchstaben a bis h (Eingänge, Reed-Seite) | D14, D27, D26, D25, D33, D32, D35, D34 |
| Zahlen 1 bis 8 (Ausgänge, Diodenseite) | D21, D19, D18, D5, D17, D16, D4, D2 |
| Pull-up 10 kΩ nach 3V3 | nur D35 und D34, je ein eigener Widerstand |
| LED-Daten | D23 über 330 Ω |
| Taster | D15 nach GND, interner Pull-up |
| OLED (optional, 0,96 Zoll) | SDA D13, SCL D22 |

Die Matrix funktioniert so: Der ESP32 zieht nacheinander jede Zahl-Leitung auf LOW und liest dabei alle Buchstaben-Leitungen. Ein geschlossener Reed zieht seine Buchstaben-Leitung auf LOW. Die Diode pro Feld verhindert Scheinkontakte, wenn mehrere Figuren gleichzeitig stehen. Der Diodenring (Kathode) zeigt immer zur Zahl-Leitung.

Die LED-Kette beginnt oben links, läuft acht Felder nach rechts, dann eine Reihe tiefer wieder nach links (Schlangenlinie) und endet unten links. Bei Weiß unten und a links liegt die erste LED damit auf a8, die letzte auf a1.

Strom: 5 V mit mindestens 3 A für LEDs und ESP32, gemeinsame Masse, ein Kondensator mit etwa 1000 µF an den LEDs, die LEDs in mehreren Zeilen einspeisen. Die erste LED entweder über eine 1N4007 versorgen (siehe Blatt 1) oder einen 74HCT125 als Pegelwandler nehmen. Die Helligkeit stellst du in der `config.h` bei `LED_BRIGHTNESS` ein, bei 64 LEDs und 3 A besser nicht über etwa 120.

## Hinweis fürs Repo

Die `config.h` enthält WLAN-Passwort, Lichess-Token und OTA-Passwort und steht deshalb in der `.gitignore`. Eingecheckt ist nur `config.example.h` mit Platzhaltern. Wurde ein Token versehentlich veröffentlicht, auf lichess.org/account/oauth/token widerrufen und ein neues anlegen.

# Anleitung: Digitales Schachbrett

Das Brett erkennt mit 64 Reed-Schaltern, auf welchen Feldern Figuren stehen, zeigt mit 64 LEDs, was du am Brett tun musst, und spielt über die Lichess-Board-API echte Partien.

## Überblick

- **Eingabe:** Jede Figur hat einen Magneten. Der Reed-Schalter unter dem Feld schließt, wenn eine Figur darübersteht. Der ESP32 liest alle 64 Felder laufend aus.
- **Anzeige am Brett:** Die LEDs zeigen, wo eine Figur hinmuss, was weg muss und wo der letzte Zug war.
- **Anzeige am Handy:** Der ESP32 hat eine eigene Webseite mit Brett, Uhr, Gegner, Partieliste und Meldungen. Ein altes iPhone neben dem Brett reicht als Display.
- **Partie wählen:** Laufende Lichess-Partien, eine neue Partie gegen die Maschine oder eine Herausforderung an einen Spieler per Name.
- **Bestätigen:** Ein Taster am Brett bestätigt die Aufstellung und sendet deinen Zug.

Zwei Dinge solltest du wissen: Das Brett erkennt nur, ob ein Feld besetzt ist, nicht welche Figur dort steht. Und Lichess erlaubt über die Board-API nur Rapid, Classical und Fernschach, kein Bullet und kein Blitz aus der Spielersuche.

## Einmalig einrichten

Diese Schritte machst du nur beim ersten Mal. Danach schaltest du das Brett nur noch ein.

1. **Lichess-Konto anlegen.** Auf lichess.org registrieren, E-Mail und Passwort selbst eintragen und die Bestätigungsmail anklicken. Das Konto ist kostenlos.
2. **Token erstellen.** Auf lichess.org/account/oauth/token ein neues Token anlegen. Haken bei "Play games with the board API" und bei "Create, accept, decline challenges". Das Token beginnt mit `lip_` und ist wie ein Passwort: nicht weitergeben.
3. **`config.h` ausfüllen.** Im Ordner `firmware/schachbrett` die Datei `config.h` öffnen und WLAN-Name (nur 2,4 GHz), WLAN-Passwort und Token eintragen. Bei `OTA_PASSWORD` kommt ein selbst gewähltes Passwort für den Upload per WLAN, oder `""` für keines.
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

> **Hinweis Umwandlung:** Wie das Brett die Figur bei einer Bauernumwandlung wählt, ist in der Firmware noch nicht geprüft. Beim ersten Test am Brett ausprobieren und hier ergänzen.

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

## Referenz: Pins und Verdrahtung

Diese Belegung gilt für die `config.h` mit `SWAP_AXES = true` und `BOARD_RANK1_TOP = false` (Weiß sitzt unten, a1 unten links).

| Funktion | Pins |
| --- | --- |
| Buchstaben a bis h (Eingänge, Reed-Seite) | D14, D27, D26, D25, D33, D32, D35, D34 |
| Zahlen 1 bis 8 (Ausgänge, Diodenseite) | D21, D19, D18, D5, D17, D16, D4, D2 |
| Pull-up 10 kΩ nach 3V3 | nur D35 und D34, je ein eigener Widerstand |
| LED-Daten | D23 über 330 Ω |
| Taster | D15 nach GND, interner Pull-up |
| OLED (optional) | SDA D13, SCL D22 |

Die Matrix funktioniert so: Der ESP32 zieht nacheinander jede Zahl-Leitung auf LOW und liest dabei alle Buchstaben-Leitungen. Ein geschlossener Reed zieht seine Buchstaben-Leitung auf LOW. Die Diode pro Feld verhindert Scheinkontakte, wenn mehrere Figuren gleichzeitig stehen. Der Diodenring (Kathode) zeigt immer zur Zahl-Leitung.

Die LED-Kette beginnt oben links, läuft acht Felder nach rechts, dann eine Reihe tiefer wieder nach links (Schlangenlinie) und endet unten links. Bei Weiß unten und a links liegt die erste LED damit auf a8, die letzte auf a1.

Strom: 5 V mit mindestens 3 A für LEDs und ESP32, gemeinsame Masse, ein Kondensator mit etwa 1000 µF an den LEDs. Die Helligkeit stellst du in der `config.h` bei `LED_BRIGHTNESS` ein, bei 64 LEDs und 3 A besser nicht über etwa 120.

## Hinweis fürs Repo

Die `config.h` enthält WLAN-Passwort, Lichess-Token und OTA-Passwort. Nicht committen: in die `.gitignore` eintragen und stattdessen eine `config.example.h` mit Platzhaltern einchecken.

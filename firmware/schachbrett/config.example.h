// Vorlage: nach config.h kopieren und eigene Werte eintragen (config.h ist in .gitignore)
#pragma once
#include <stdint.h>

#define WIFI_SSID      "HIER_EINTRAGEN"        // nur 2,4 GHz
#define WIFI_PASS      "HIER_EINTRAGEN"
#define LICHESS_TOKEN  "HIER_EINTRAGEN"   // Rechte: board:play und challenge:write

#define LED_BRIGHTNESS 60                 // 0..255, bei 64 LEDs und 3 A Netzteil nicht ueber ~120
constexpr bool SWAP_AXES = true;   // true: 34er-Gruppe = Buchstaben a-h, 21er-Gruppe = Zahlen 1-8
#define BOARD_RANK1_TOP false   // Weiss sitzt unten: a1 unten links
// LED-Kette: wo beginnt sie und in welche Richtung laeuft sie? (Ansicht von oben, Spieler/Weiss unten, a1 links unten)
#define LED_SERPENTINE   true    // jede zweite Linie laeuft zurueck (Schlangenlinie)
#define LED_START_TOP    true    // erste LED in der oberen Reihe (false = untere Reihe)
#define LED_START_LEFT   true    // erste LED auf der linken Seite (false = rechte Seite)
#define LED_COLUMNWISE   false   // Kette laeuft zuerst senkrecht (Spalte fuer Spalte) statt waagerecht

// Zeilen: Zeile 0 = die dem Spieler naechste Reihe, Spalte 0 = links
constexpr uint8_t ROW_PINS[8] = {14, 27, 26, 25, 33, 32, 35, 34};  // linke Pinleiste der Reihe nach. GPIO34+35: je externer 10k Pull-up nach 3V3!
constexpr uint8_t COL_PINS[8] = {21, 19, 18, 5, 17, 16, 4, 2};     // Reihenfolge = Zahlen 1-8, Weiss unten
constexpr uint8_t LED_PIN = 23;
constexpr uint8_t BTN_PIN = 15;   // Taster nach GND (interner Pull-up)
constexpr uint8_t SDA_PIN = 13;   // OLED SDA (D21 ist jetzt Spalte)
constexpr uint8_t SCL_PIN = 22;

// Over-the-Air-Update (Hochladen ueber WLAN)
#define OTA_HOSTNAME   "schachbrett"
#define OTA_PASSWORD   "HIER_EINTRAGEN"   // fragt die Arduino IDE beim Hochladen ab

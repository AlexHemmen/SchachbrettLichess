// Digitales Schachbrett mit Lichess (Board API)
// ESP32 + 8x8 Reed-Matrix + 64x WS2812B + OLED (I2C) + Taster
// Bibliotheken: Adafruit NeoPixel, U8g2, ArduinoJson (Version 7)
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include <Adafruit_NeoPixel.h>
#include <U8g2lib.h>
#include "config.h"
#include "chess.h"
#include "web_ui.h"

using namespace chess;

// ---------- Hardware ----------
Adafruit_NeoPixel strip(64, LED_PIN, NEO_GRB + NEO_KHZ800);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
WebServer server(80);

// ---------- Zustand ----------
enum State { ST_IDLE, ST_LOADING, ST_SETUP, ST_PLAY, ST_OVER };
State state = ST_IDLE;

String myId;                 // Lichess-Benutzername (klein geschrieben)
String gameId, oppName = "Gegner", resultText, message;
uint32_t messageUntil = 0;
bool iAmWhite = true;
Position pos;                // erwartete Stellung laut Lichess
String initialFen = "startpos";
int moveCount = 0;
String lastMove;
long wtime = 0, btime = 0;
uint32_t clockStamp = 0;
bool gameActive = false;
bool synced = false;         // Brett stimmt mit pos ueberein
bool sending = false;
uint32_t sendingSince = 0;
bool promoPending = false;   // Umwandlung wartet auf die Wahl der Figur
Move promoMove;
constexpr uint32_t AUTO_SEND_MS = 2000;   // so lange muss die Figur ruhig stehen
uint64_t liftedMask = 0;     // Felder, die in diesem Zug schon einmal leer waren
int autoSentFor = -1;        // Zugnummer, fuer die schon automatisch gesendet wurde

uint64_t occ = 0;            // gemessene Belegung (Feldindex, a1 = 0), fuer die Spielerfarbe gedreht
uint64_t stableRaw = 0;      // Rohwert: Bit = zeile*8 + spalte

// ---------- Stream ----------
WiFiClientSecure streamClient;
String lineBuf;
uint32_t lastStreamData = 0, lastStreamTry = 0, loadingSince = 0;

// ---------- Hilfen ----------
inline bool myTurn() { return pos.whiteToMove == iAmWhite; }

void setMessage(const String& m, uint32_t ms = 4000) {
  message = m;
  messageUntil = millis() + ms;
}

int physToSq(int r, int c) { return iAmWhite ? r * 8 + c : (7 - r) * 8 + (7 - c); }

void sqToPhys(int s, int& r, int& c) {
  if (iAmWhite) { r = s >> 3; c = s & 7; }
  else { r = 7 - (s >> 3); c = 7 - (s & 7); }
}

int ledIndex(int r, int c) {   // r: 0 = Spielerseite (unten), c: 0 = links (a)
  int x = c, y = BOARD_RANK1_TOP ? r : 7 - r;   // y: 0 = oben
  if (!LED_START_LEFT) x = 7 - x;
  if (!LED_START_TOP)  y = 7 - y;
  int line = LED_COLUMNWISE ? x : y;
  int pos  = LED_COLUMNWISE ? y : x;
  if (LED_SERPENTINE && (line & 1)) pos = 7 - pos;
  return line * 8 + pos;
}

uint64_t mapOcc(uint64_t raw) {
  uint64_t o = 0;
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 8; c++)
      if ((raw >> (r * 8 + c)) & 1) o |= 1ULL << physToSq(r, c);
  return o;
}

// ---------- Matrix ----------
uint64_t rawScan() {
  uint64_t raw = 0;
  for (int c = 0; c < 8; c++) {
    digitalWrite(COL_PINS[c], LOW);
    delayMicroseconds(40);
    for (int r = 0; r < 8; r++)
      if (digitalRead(ROW_PINS[r]) == LOW) raw |= SWAP_AXES ? (1ULL << (c * 8 + r)) : (1ULL << (r * 8 + c));
    digitalWrite(COL_PINS[c], HIGH);
  }
  return raw;
}

void scanLoop() {
  static uint32_t t = 0;
  static uint64_t last = 0;
  static uint8_t same = 0;
  if (millis() - t < 5) return;
  t = millis();
  uint64_t r = rawScan();
  if (r == last) { if (same < 255) same++; }
  else { same = 0; last = r; }
  if (same >= 4) stableRaw = r;   // ~20 ms stabil
  occ = mapOcc(stableRaw);
}

// ---------- Taster ----------
void handleConfirm();
volatile bool btnPressed = false;
volatile uint32_t btnEdge = 0;

void IRAM_ATTR buttonIsr() {   // merkt sich den Druck auch waehrend eines Netzwerkaufrufs
  uint32_t now = millis();
  if (digitalRead(BTN_PIN) == LOW && now - btnEdge > 50) btnPressed = true;
  btnEdge = now;
}

void buttonLoop() {
  if (!btnPressed) return;
  btnPressed = false;
  for (int i = 0; i < 6; i++) { delay(6); scanLoop(); }   // Belegung frisch einlesen
  handleConfirm();
}

// ---------- Lichess HTTP ----------
int lichess(const char* method, const String& path, const String& body, String* resp) {
  WiFiClientSecure c;
  c.setInsecure();   // kein Zertifikats-Check (einfach); fuer mehr Sicherheit setCACert() nutzen
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(c, "https://lichess.org" + path)) return -1;
  http.addHeader("Authorization", String("Bearer ") + LICHESS_TOKEN);
  http.addHeader("User-Agent", "ESP32-Chessboard");
  int code;
  if (strcmp(method, "GET") == 0) code = http.GET();
  else {
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    code = http.POST(body);
  }
  if (resp) *resp = (code > 0) ? http.getString() : String("");
  http.end();
  return code;
}

// Eigene Verbindung fuer Zuege: bleibt offen, damit beim Senden kein neuer TLS-Aufbau noetig ist
WiFiClientSecure moveClient;
HTTPClient moveHttp;
uint32_t moveUsed = 0;

int moveRequest(bool post, const String& path) {
  if (!moveHttp.begin(moveClient, "https://lichess.org" + path)) return -1;
  moveHttp.setTimeout(8000);
  moveHttp.addHeader("Authorization", String("Bearer ") + LICHESS_TOKEN);
  moveHttp.addHeader("User-Agent", "ESP32-Chessboard");
  int code = post ? moveHttp.POST("") : moveHttp.GET();
  if (code > 0) moveHttp.getString();   // Antwort ganz lesen, sonst ist die Verbindung nicht wiederverwendbar
  moveHttp.end();
  if (code < 0) moveClient.stop();
  moveUsed = millis();
  return code;
}

// Verbindung vorwaermen: wenn du an den Zug kommst, danach alle 30 s, aber nie waehrend eine Figur angehoben ist
void warmLoop() {
  static int warmedFor = -1;
  if (state != ST_PLAY || !gameActive || !myTurn() || !synced || sending) return;
  bool lifted = occ != occupancy(pos);
  bool newTurn = warmedFor != moveCount;
  bool stale = millis() - moveUsed > 30000;
  if (!lifted && (newTurn || stale)) {
    warmedFor = moveCount;
    moveRequest(false, "/api/account");
  }
}

void fetchAccount() {
  String r;
  if (lichess("GET", "/api/account", "", &r) == 200) {
    JsonDocument d;
    if (!deserializeJson(d, r)) myId = String(d["id"] | "");
  }
}

bool openStream() {
  streamClient.stop();
  streamClient.setInsecure();
  if (!streamClient.connect("lichess.org", 443)) return false;
  streamClient.print(String("GET /api/board/game/stream/") + gameId + " HTTP/1.1\r\n" +
                     "Host: lichess.org\r\nAuthorization: Bearer " LICHESS_TOKEN "\r\n" +
                     "Accept: application/x-ndjson\r\nUser-Agent: ESP32-Chessboard\r\n" +
                     "Connection: keep-alive\r\n\r\n");
  uint32_t t0 = millis();
  bool first = true, ok = false;
  while (millis() - t0 < 8000) {
    if (!streamClient.connected() && !streamClient.available()) break;
    if (!streamClient.available()) { delay(5); continue; }
    String l = streamClient.readStringUntil('\n');
    l.trim();
    if (first) { ok = l.indexOf(" 200") > 0; first = false; }
    if (l.length() == 0) break;   // Ende der Header
  }
  if (!ok) { streamClient.stop(); return false; }
  lineBuf = "";
  lastStreamData = millis();
  return true;
}

// ---------- Partie aufbauen ----------
String resultFrom(const char* status, const char* winner) {
  String s = status;
  String grund = s == "mate" ? "Matt" : s == "resign" ? "Aufgabe" : (s == "timeout" || s == "outoftime") ? "Zeit" :
                 s == "draw" ? "Remis" : s == "stalemate" ? "Patt" : s == "aborted" ? "Abgebrochen" : s;
  String w = winner;
  if (w.length()) return String(((w == "white") == iAmWhite) ? "Gewonnen" : "Verloren") + " (" + grund + ")";
  return grund;
}

void applyState(JsonVariantConst s) {
  const char* mv = s["moves"] | "";
  wtime = s["wtime"] | 2000000000L;   // ohne Uhr (Fernschach/unbegrenzt): sehr grosser Wert
  btime = s["btime"] | 2000000000L;
  clockStamp = millis();
  const char* status = s["status"] | "started";

  if (initialFen == "startpos" || !fromFen(pos, initialFen.c_str())) setStart(pos);
  moveCount = 0;
  lastMove = "";
  String m = mv;
  int i = 0;
  while (i < (int)m.length()) {
    int j = m.indexOf(' ', i);
    if (j < 0) j = m.length();
    String u = m.substring(i, j);
    if (u.length() >= 4) {
      if (!playUci(pos, u.c_str())) { setMessage("Zug unbekannt: " + u, 8000); }
      lastMove = u;
      moveCount++;
    }
    i = j + 1;
  }

  gameActive = (strcmp(status, "started") == 0 || strcmp(status, "created") == 0);
  sending = false;
  promoPending = false;
  liftedMask = 0;
  synced = (occ == occupancy(pos));
  if (!gameActive) {
    resultText = resultFrom(status, s["winner"] | "");
    if (state == ST_PLAY || state == ST_SETUP) state = ST_OVER;
  }
}

void handleLine(String& line) {
  line.trim();
  if (line.length() == 0 || line[0] != '{') return;   // Keepalive oder Chunk-Groesse
  JsonDocument d;
  if (deserializeJson(d, line)) return;
  const char* type = d["type"] | "";
  if (strcmp(type, "gameFull") == 0) {
    initialFen = String(d["initialFen"] | "startpos");
    JsonVariantConst w = d["white"], b = d["black"];
    if (w["aiLevel"].is<int>()) iAmWhite = false;
    else if (b["aiLevel"].is<int>()) iAmWhite = true;
    else if (myId.length()) iAmWhite = (String(w["id"] | "") == myId);
    JsonVariantConst o = iAmWhite ? b : w;
    if (o["aiLevel"].is<int>()) oppName = "Stockfish " + String((int)o["aiLevel"]);
    else oppName = String(o["name"] | o["id"] | "Gegner");
    applyState(d["state"]);
    if (state == ST_LOADING) state = gameActive ? ST_SETUP : ST_OVER;
  } else if (strcmp(type, "gameState") == 0) {
    applyState(d.as<JsonVariantConst>());
  }
}

void pollStream() {
  if (state == ST_IDLE) return;
  if (streamClient.connected() || streamClient.available()) {
    while (streamClient.available()) {
      char c = streamClient.read();
      lastStreamData = millis();
      if (c == '\n') { handleLine(lineBuf); lineBuf = ""; }
      else if (c != '\r' && lineBuf.length() < 8000) lineBuf += c;
    }
    if (millis() - lastStreamData > 60000) streamClient.stop();   // Funkstille -> neu verbinden
  } else if (gameActive && millis() - lastStreamTry > 3000 && WiFi.status() == WL_CONNECTED) {
    lastStreamTry = millis();
    openStream();
  }
  if (state == ST_LOADING && millis() - loadingSince > 12000) {
    streamClient.stop();
    state = ST_IDLE;
    setMessage("Laden fehlgeschlagen");
  }
}

void loadGame(const String& id) {
  gameId = id;
  setStart(pos);
  moveCount = 0; lastMove = ""; resultText = ""; sending = false; synced = false; promoPending = false; liftedMask = 0; autoSentFor = -1;
  gameActive = true;
  state = ST_LOADING;
  loadingSince = millis();
  if (!myId.length()) fetchAccount();
  if (!openStream()) { state = ST_IDLE; setMessage("Verbindung zu Lichess fehlgeschlagen", 6000); }
}

void leaveGame() {
  streamClient.stop();
  state = ST_IDLE;
  gameId = "";
  gameActive = false;
  promoPending = false;
}

// ---------- Bedienung ----------
void submitMove(Move m);
void sendMove(const char* uci) {
  String path = String("/api/board/game/") + gameId + "/move/" + uci;
  uint32_t t0 = millis();
  int code = moveRequest(true, path);
  if (code < 0) code = moveRequest(true, path);   // Verbindung war tot: einmal neu versuchen
  Serial.printf("Zug %s: HTTP %d nach %lu ms\n", uci, code, (unsigned long)(millis() - t0));
  if (code == 200) {
    sending = true;
    sendingSince = millis();
    setMessage(String("Gesendet: ") + uci + " (" + String((millis() - t0) / 1000.0f, 1) + " s)", 3000);
  } else {
    setMessage("Fehler " + String(code) + ": Zug nicht angenommen", 6000);
    synced = false;   // LEDs zeigen, wie der alte Stand wiederhergestellt wird
  }
}

void handleConfirm() {
  switch (state) {
    case ST_SETUP:
      if (occ == occupancy(pos)) { state = ST_PLAY; synced = true; setMessage("Viel Erfolg!", 3000); }
      else setMessage("Aufstellung stimmt noch nicht");
      break;
    case ST_PLAY: {
      if (!gameActive) break;
      if (!myTurn()) { setMessage("Gegner ist am Zug"); break; }
      if (sending) break;
      promoPending = false;   // erneuter Tastendruck prueft die Stellung neu
      if (!synced) { setMessage("Erst Gegnerzug ausfuehren"); break; }
      if (occ == occupancy(pos)) { setMessage("Noch kein Zug gemacht"); break; }
      Move m;
      bool sure;
      if (matchMove(pos, occ, liftedMask, m, sure)) {
        submitMove(m);
      } else {
        setMessage("Ungueltig - Zug zuruecknehmen", 6000);
        synced = false;
      }
      break;
    }
    case ST_OVER: leaveGame(); break;
    default: break;
  }
}

void submitMove(Move m) {
  autoSentFor = moveCount;
  if (m.promo) {        // erst die Figur auf der Webseite waehlen
    promoMove = m;
    promoPending = true;
    setMessage("Umwandlung: Figur waehlen", 6000);
    return;
  }
  char u[6];
  toUci(m, u);
  sendMove(u);
}

// Sendet von selbst, sobald ein eindeutiger Zug 2 s lang steht
void autoLoop() {
  static uint64_t lastOcc = 0;
  static uint32_t since = 0;
  if (occ != lastOcc) { lastOcc = occ; since = millis(); }
  if (state != ST_PLAY || !gameActive || !myTurn() || !synced || sending) return;
  uint64_t expect = occupancy(pos);
  if (occ == expect) { liftedMask = 0; promoPending = false; autoSentFor = -1; return; }
  liftedMask |= expect & ~occ;
  if (autoSentFor == moveCount || millis() - since < AUTO_SEND_MS) return;
  Move m;
  bool sure;
  if (matchMove(pos, occ, liftedMask, m, sure) && sure) submitMove(m);
}

// Wahl der Umwandlungsfigur von der Webseite: q, r, b oder n
void choosePromotion(char p) {
  if (state != ST_PLAY || !promoPending || sending || !gameActive) return;
  if (p != 'q' && p != 'r' && p != 'b' && p != 'n') return;
  if (occ != occupancy(chess::apply(pos, promoMove))) { setMessage("Erst die Figur aufs Feld stellen"); return; }
  promoMove.promo = p;
  promoPending = false;
  char u[6];
  toUci(promoMove, u);
  sendMove(u);
}

// ---------- LEDs ----------
uint32_t col(uint8_t r, uint8_t g, uint8_t b) { return strip.Color(r, g, b); }

void setSq(int s, uint32_t c) {
  int r, cc;
  sqToPhys(s, r, cc);
  strip.setPixelColor(ledIndex(r, cc), c);
}

void renderLeds() {
  static uint32_t last = 0;
  if (millis() - last < 40) return;
  last = millis();
  strip.clear();
  bool blink = (millis() / 400) % 2;
  uint64_t expect = occupancy(pos);

  if (state == ST_SETUP || state == ST_PLAY) {
    bool fix = (occ != expect) && (state == ST_SETUP || !myTurn() || !synced);
    if (fix || state == ST_SETUP) {
      for (int s = 0; s < 64; s++) {
        bool e = (expect >> s) & 1, o = (occ >> s) & 1;
        if (e && !o) setSq(s, col(0, 90, 255));                       // hier hinstellen
        else if (!e && o) setSq(s, blink ? col(255, 0, 0) : 0);      // wegnehmen
        else if (e && o && state == ST_SETUP) setSq(s, col(0, 25, 0)); // stimmt
      }
    }
    if (state == ST_PLAY && lastMove.length() >= 4) {                // letzter Zug in Gelb
      Move m;
      if (parseUci(lastMove.c_str(), m)) {
        for (int s : {(int)m.from, (int)m.to}) {
          bool e = (expect >> s) & 1, o = (occ >> s) & 1;
          if (!fix || (e == o)) setSq(s, col(70, 55, 0));
        }
      }
    }
    if (state == ST_PLAY && !fix) {                                  // eigener Zug: Aenderung sofort zeigen
      for (int s = 0; s < 64; s++) {
        bool e = (expect >> s) & 1, o = (occ >> s) & 1;
        if (e && !o) setSq(s, col(0, 90, 255));                       // angehoben
        else if (!e && o) setSq(s, col(0, 120, 0));                   // neu hingestellt
      }
    }
    if (state == ST_PLAY && !fix && inCheck(pos)) {                  // Schach: Koenig blinkt rot
      int ks = kingSquare(pos, pos.whiteToMove);
      if (ks >= 0) setSq(ks, blink ? col(255, 0, 0) : col(90, 0, 0));
    }
  } else if (state == ST_OVER) {
    // sanftes Pulsieren: gruen = gewonnen, rot = verloren, gelb = Remis/sonstiges
    float k = 0.25f + 0.25f * (1 + sinf(millis() / 400.0f));
    uint8_t R = 0, G = 0;
    if (resultText.startsWith("Gewonnen")) G = 200;
    else if (resultText.startsWith("Verloren")) R = 200;
    else { R = 180; G = 140; }
    for (int i = 0; i < 64; i++) strip.setPixelColor(i, col(R * k, G * k, 0));
    if (inCheck(pos)) {                                               // Matt: Koenig dauerhaft hell rot
      int ks = kingSquare(pos, pos.whiteToMove);
      if (ks >= 0) setSq(ks, col(255, 0, 0));
    }
  } else if (state == ST_LOADING) {
    int p = (millis() / 80) % 64;
    strip.setPixelColor(p, col(0, 60, 120));
  } else {
    // Ruhezustand: Brett zeigt gemessene Figuren leise in Weiss
    for (int s = 0; s < 64; s++)
      if ((occ >> s) & 1) setSq(s, col(10, 10, 10));
  }
  strip.show();
}

// ---------- OLED ----------
String fmtTime(long ms) {
  if (ms >= 1900000000L) return "--:--";
  if (ms < 0) ms = 0;
  long s = ms / 1000;
  char b[12];
  if (s >= 3600) snprintf(b, sizeof b, "%ld:%02ld:%02ld", s / 3600, (s % 3600) / 60, s % 60);
  else snprintf(b, sizeof b, "%02ld:%02ld", s / 60, s % 60);
  return String(b);
}

long remaining(bool white) {
  long t = white ? wtime : btime;
  if (t >= 1900000000L) return t;   // ohne Uhr
  if (gameActive && moveCount >= 2 && pos.whiteToMove == white) t -= (long)(millis() - clockStamp);
  return t < 0 ? 0 : t;
}

int countBits(uint64_t v) { int n = 0; while (v) { v &= v - 1; n++; } return n; }

void drawOled() {
  static uint32_t last = 0;
  if (millis() - last < 250) return;
  last = millis();
  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tf);
  if (millis() > messageUntil) message = "";

  if (state == ST_IDLE || state == ST_LOADING) {
    oled.drawStr(0, 12, state == ST_LOADING ? "Lade Partie..." : "Schach-Brett");
    if (WiFi.status() == WL_CONNECTED) {
      oled.drawStr(0, 30, WiFi.localIP().toString().c_str());
      oled.drawStr(0, 46, "Partie im Browser");
      oled.drawStr(0, 58, "waehlen");
    } else oled.drawStr(0, 30, "WLAN verbinden...");
    if (message.length()) oled.drawStr(0, 62, message.c_str());
  } else if (state == ST_SETUP) {
    uint64_t e = occupancy(pos);
    oled.drawStr(0, 12, "Figuren aufstellen");
    char b[32];
    snprintf(b, sizeof b, "Fehlt: %d  Zuviel: %d", countBits(e & ~occ), countBits(occ & ~e));
    oled.drawStr(0, 30, b);
    oled.drawStr(0, 46, (occ == e) ? "Passt! Knopf = Start" : "Blau=hinstellen Rot=weg");
    if (message.length()) oled.drawStr(0, 62, message.c_str());
  } else if (state == ST_OVER) {
    oled.drawStr(0, 12, "Partie beendet");
    oled.drawStr(0, 30, resultText.c_str());
    oled.drawStr(0, 58, "Knopf = Menue");
  } else {
    bool me = iAmWhite;
    oled.drawStr(0, 15, "Geg");
    oled.drawStr(0, 38, "Du");
    oled.setFont(u8g2_font_logisoso16_tn);
    oled.drawStr(30, 17, fmtTime(remaining(!me)).c_str());
    oled.drawStr(30, 40, fmtTime(remaining(me)).c_str());
    oled.setFont(u8g2_font_6x12_tf);
    int ay = myTurn() ? 33 : 10;                      // Pfeil beim Spieler, der am Zug ist
    oled.drawTriangle(118, ay, 118, ay + 10, 126, ay + 5);
    String l1, l2;
    if (message.length()) { l1 = message; }
    else if (!gameActive) l1 = resultText;
    else if (!synced && lastMove.length()) { l1 = "Gegnerzug: " + lastMove; l2 = "Figuren so stellen"; }
    else if (!synced) l1 = "Brett angleichen";
    else if (sending) l1 = "Sende Zug...";
    else if (promoPending) { l1 = "Umwandlung"; l2 = "Am Handy waehlen"; }
    else if (myTurn()) { l1 = "Du bist dran"; l2 = "Zug geht nach 2 s"; }
    else { l1 = "Gegner denkt..."; }
    oled.drawStr(0, 53, l1.c_str());
    if (l2.length()) oled.drawStr(0, 64, l2.c_str());
  }
  oled.sendBuffer();
}

// ---------- Webserver ----------
const char* stateName() {
  switch (state) {
    case ST_LOADING: return "loading";
    case ST_SETUP: return "setup";
    case ST_PLAY: return "play";
    case ST_OVER: return "over";
    default: return "idle";
  }
}

void sendJson(JsonDocument& d, int code = 200) {
  String s;
  serializeJson(d, s);
  server.send(code, "application/json", s);
}

void apiStatus() {
  JsonDocument d;
  d["state"] = stateName();
  d["ip"] = WiFi.localIP().toString();
  d["opp"] = oppName;
  d["white"] = iAmWhite;
  String b, o;
  for (int i = 0; i < 64; i++) {
    b += (pos.sq[i] == ' ') ? '.' : pos.sq[i];
    o += ((occ >> i) & 1) ? '1' : '0';
  }
  d["board"] = b;
  d["occ"] = o;
  d["last"] = lastMove;
  d["wt"] = remaining(true);    // Restzeit jetzt, nicht Stand beim letzten Zug
  d["bt"] = remaining(false);
  d["turnW"] = pos.whiteToMove;
  d["run"] = gameActive && moveCount >= 2 && (state == ST_PLAY || state == ST_SETUP);
  d["synced"] = synced;
  d["promo"] = promoPending;
  d["msg"] = (millis() < messageUntil) ? message : (state == ST_OVER ? resultText : String(""));
  sendJson(d);
}

void apiGames() {
  String r;
  int code = lichess("GET", "/api/account/playing?nb=20", "", &r);
  JsonDocument out;
  if (code != 200) {
    out["error"] = (code == 401) ? "Token ungueltig" : String("HTTP ") + code;
    sendJson(out);
    return;
  }
  JsonDocument filter;
  JsonObject f = filter["nowPlaying"][0].to<JsonObject>();
  f["gameId"] = true; f["color"] = true; f["isMyTurn"] = true; f["secondsLeft"] = true;
  f["speed"] = true; f["rated"] = true; f["opponent"] = true;
  f["variant"]["key"] = true; f["compat"]["board"] = true;
  JsonDocument in;
  if (deserializeJson(in, r, DeserializationOption::Filter(filter))) {
    out["error"] = "Antwort nicht lesbar";
    sendJson(out);
    return;
  }
  JsonArray arr = out.to<JsonArray>();
  for (JsonObject g : in["nowPlaying"].as<JsonArray>()) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = g["gameId"];
    o["color"] = g["color"];
    o["opp"] = g["opponent"]["username"] | "Stockfish";
    if (g["opponent"]["rating"].is<int>()) o["rating"] = g["opponent"]["rating"];
    o["speed"] = g["speed"];
    o["rated"] = g["rated"];
    o["myTurn"] = g["isMyTurn"];
    o["secs"] = g["secondsLeft"] | 0;
    bool std = String(g["variant"]["key"] | "standard") == "standard";
    o["ok"] = std && (g["compat"]["board"] | true);
  }
  String s;
  serializeJson(out, s);
  server.send(200, "application/json", s);
}

bool validId(const String& s) {
  if (s.length() < 8 || s.length() > 12) return false;
  for (char c : s) if (!isalnum((unsigned char)c)) return false;
  return true;
}

void apiLoad() {
  String id = server.arg("id");
  if (!validId(id)) { server.send(400, "text/plain", "id ungueltig"); return; }
  id = id.substring(0, 8);
  loadGame(id);
  server.send(200, "text/plain", "ok");
}

void apiNew() {
  int level = constrain(server.arg("level").toInt(), 1, 8);
  int limit = server.arg("limit").toInt();
  int inc = constrain(server.arg("inc").toInt(), 0, 60);
  String color = server.arg("color");
  if (color != "white" && color != "black") color = "random";
  String body = "level=" + String(level) + "&color=" + color;
  if (limit > 0) {
    limit = constrain(limit, 60, 10800);
    body += "&clock.limit=" + String(limit) + "&clock.increment=" + String(inc);
  }   // limit 0 = ohne Uhr
  String r;
  int code = lichess("POST", "/api/challenge/ai", body, &r);
  JsonDocument d;
  if (code == 201 || code == 200) {
    JsonDocument in;
    if (!deserializeJson(in, r)) d["id"] = String(in["id"] | "");
    else d["error"] = "Antwort nicht lesbar";
  } else d["error"] = String("Lichess HTTP ") + code + " (Token-Recht challenge:write?)";
  sendJson(d);
}

// ---------- Gegner herausfordern (Name) ----------
bool pairing = false;
uint32_t pairSince = 0, pairLast = 0;

bool validName(const String& n) {
  if (n.length() < 2 || n.length() > 30) return false;
  for (char c : n) if (!(isalnum((unsigned char)c) || c == '_' || c == '-')) return false;
  return true;
}

void apiPair() {
  String user = server.arg("user");
  user.trim();
  int minutes = constrain(server.arg("time").toInt(), 1, 180);
  int inc = constrain(server.arg("inc").toInt(), 0, 60);
  if (!validName(user)) {
    server.send(200, "text/plain", "Bitte den Lichess-Namen des Gegners eintragen (Zufallsgegner ist noch nicht eingebaut)");
    return;
  }
  String body = "rated=false&clock.limit=" + String(minutes * 60) + "&clock.increment=" + String(inc);
  String r;
  int code = lichess("POST", "/api/challenge/" + user, body, &r);
  if (code == 200 || code == 201) {
    pairing = true;
    pairSince = millis();
    pairLast = 0;
    server.send(200, "text/plain", "Herausforderung an " + user + " gesendet. Warte auf Annahme (max. 2 Minuten)");
  } else {
    server.send(200, "text/plain", "Herausforderung fehlgeschlagen (HTTP " + String(code) + "). Name richtig? Token-Recht challenge:write?");
  }
}

void pairLoop() {
  if (!pairing) return;
  if (state != ST_IDLE || millis() - pairSince > 120000UL) {
    if (millis() - pairSince > 120000UL) setMessage("Keine Antwort vom Gegner", 6000);
    pairing = false;
    return;
  }
  if (millis() - pairLast < 3000) return;
  pairLast = millis();
  String r;
  if (lichess("GET", "/api/account/playing?nb=3", "", &r) != 200) return;
  JsonDocument in;
  if (deserializeJson(in, r)) return;
  JsonArray a = in["nowPlaying"].as<JsonArray>();
  if (a.size() > 0) {
    String id = String(a[0]["gameId"] | "");
    if (validId(id)) { pairing = false; loadGame(id.substring(0, 8)); }
  }
}

void apiResign() {
  if (state == ST_PLAY && gameId.length()) {
    String r;
    int code = lichess("POST", String("/api/board/game/") + gameId + "/resign", "", &r);
    setMessage(code == 200 ? "Aufgegeben" : "Fehler " + String(code));
  }
  server.send(200, "text/plain", "ok");
}

void setupServer() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, apiStatus);
  server.on("/api/games", HTTP_GET, apiGames);
  server.on("/api/load", HTTP_POST, apiLoad);
  server.on("/api/new", HTTP_POST, apiNew);
  server.on("/api/pair", HTTP_POST, apiPair);
  server.on("/api/confirm", HTTP_POST, []() { handleConfirm(); server.send(200, "text/plain", "ok"); });
  server.on("/api/promote", HTTP_POST, []() { choosePromotion(server.arg("p")[0]); server.send(200, "text/plain", "ok"); });
  server.on("/api/leave", HTTP_POST, []() { leaveGame(); server.send(200, "text/plain", "ok"); });
  server.on("/api/resign", HTTP_POST, apiResign);
  server.begin();
}

// ---------- Start ----------
void bootAnimation() {
  for (int i = 0; i < 64; i++) {
    strip.clear();
    strip.setPixelColor(i, strip.ColorHSV(i * 1024, 255, 200));
    strip.show();
    delay(8);
  }
  strip.clear();
  strip.show();
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 8; i++) {
    pinMode(COL_PINS[i], OUTPUT);
    digitalWrite(COL_PINS[i], HIGH);
    pinMode(ROW_PINS[i], ROW_PINS[i] >= 34 ? INPUT : INPUT_PULLUP);
  }
  pinMode(BTN_PIN, BTN_PIN >= 34 ? INPUT : INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BTN_PIN), buttonIsr, CHANGE);
  moveClient.setInsecure();
  moveHttp.setReuse(true);

  Wire.begin(SDA_PIN, SCL_PIN);
  oled.begin();
  Wire.setClock(400000);
  strip.begin();
  strip.setBrightness(LED_BRIGHTNESS);
  bootAnimation();
  setStart(pos);

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(0, 12, "Schach-Brett");
  oled.drawStr(0, 30, "Verbinde WLAN...");
  oled.sendBuffer();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(250);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Seite: http://");
    Serial.println(WiFi.localIP());
    fetchAccount();
    #ifdef OTA_HOSTNAME
    ArduinoOTA.setHostname(OTA_HOSTNAME);
#else
    ArduinoOTA.setHostname("schachbrett");
#endif
#ifdef OTA_PASSWORD
    if (strlen(OTA_PASSWORD) > 0) ArduinoOTA.setPassword(OTA_PASSWORD);
#endif
    ArduinoOTA.begin();   // Upload per WLAN: in der Arduino-IDE Port "schachbrett" waehlen
  }
  setupServer();
}

void loop() {
  ArduinoOTA.handle();
  server.handleClient();
  scanLoop();
  buttonLoop();
  pollStream();
  pairLoop();
  warmLoop();
  autoLoop();

  if (state == ST_PLAY || state == ST_SETUP) {
    if (occ == occupancy(pos)) synced = true;
    if (sending && millis() - sendingSince > 5000) sending = false;
  }
  if (!myId.length() && WiFi.status() == WL_CONNECTED) {
    static uint32_t t = 0;
    if (millis() - t > 15000) { t = millis(); fetchAccount(); }
  }

  renderLeds();
  drawOled();
}

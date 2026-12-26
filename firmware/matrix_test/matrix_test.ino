// Matrix-Test: zeigt im Browser live, welche Felder gedrueckt sind.
// Board: ESP32 Dev Module. Bibliothek fuer die LEDs: Adafruit NeoPixel (optional).
// Nach dem Start im seriellen Monitor (115200) die Adresse ablesen und im Browser oeffnen.
// Klappt das WLAN nicht, macht der ESP32 sein eigenes WLAN "Schachbrett-Test" auf: http://192.168.4.1

#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_NeoPixel.h>

#define WIFI_SSID "HuberHemmen"
#define WIFI_PASS "HuberHemmenBandit"
#define LEDS_AN   true            // gedrueckte Felder leuchten gruen (false = LEDs aus)

// Gleiche Pins wie in config.h (Zeile 0 = Spielerseite, Spalte 0 = links)
const bool SWAP_AXES = true;   // true: 34er-Gruppe = Buchstaben a-h, 21er-Gruppe = Zahlen 1-8
const uint8_t ROW_PINS[8] = {14, 27, 26, 25, 33, 32, 35, 34};   // Eingaenge, D34/D35 mit externem Pull-up
const uint8_t COL_PINS[8] = {2, 4, 16, 17, 5, 18, 19, 21};      // Ausgaenge
const uint8_t LED_PIN = 23;
// LED-Kette (siehe config.h)
const bool SERPENTINE = true, START_TOP = true, START_LEFT = true, COLUMNWISE = false;
const bool RANK1_TOP = true;      // a1 liegt in deiner Ansicht oben links, h8 unten rechts

WebServer server(80);
Adafruit_NeoPixel strip(64, LED_PIN, NEO_GRB + NEO_KHZ800);
uint64_t pressed = 0;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="de"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Schachbrett Test</title>
<style>
body{font-family:system-ui,sans-serif;background:#111;color:#eee;margin:0;padding:16px;text-align:center}
h1{font-size:18px;font-weight:600;margin:0 0 12px}
#b{display:grid;grid-template-columns:20px repeat(8,1fr);gap:3px;max-width:440px;margin:0 auto}
.c{aspect-ratio:1;border-radius:4px;background:#2a2a2a;display:flex;align-items:center;justify-content:center;font-size:11px;color:#666}
.c.d{background:#1b1b1b}
.c.on{background:#2ecc71;color:#041;font-weight:700}
.l{display:flex;align-items:center;justify-content:center;font-size:12px;color:#888}
#t{margin-top:14px;font-size:15px;min-height:22px}
</style>
<h1>Schachbrett Test</h1><div id="b"></div><div id="t"></div>
<script>
const b=document.getElementById('b'),t=document.getElementById('t'),cells=[];
const TOP1=true;
for(let k=0;k<8;k++){
  const r=TOP1?k:7-k;
  b.insertAdjacentHTML('beforeend','<div class="l">'+(r+1)+'</div>');
  for(let c=0;c<8;c++){
    const d=document.createElement('div');
    d.className='c'+((r+c)%2==0?' d':'');
    d.textContent='abcdefgh'[c]+(r+1);
    b.appendChild(d); cells[r*8+c]=d;
  }
}
async function tick(){
  try{
    const s=await (await fetch('/s')).text(), on=[];
    for(let i=0;i<64;i++){
      const x=s[i]==='1'; cells[i].classList.toggle('on',x);
      if(x) on.push(cells[i].textContent);
    }
    t.textContent=on.length?('gedrueckt: '+on.join(', ')):'nichts gedrueckt';
  }catch(e){t.textContent='keine Verbindung'}
  setTimeout(tick,150);
}
tick();
</script></html>)HTML";

uint64_t scan() {
  uint64_t m = 0;
  for (int c = 0; c < 8; c++) {
    digitalWrite(COL_PINS[c], LOW);
    delayMicroseconds(60);
    for (int r = 0; r < 8; r++)
      if (digitalRead(ROW_PINS[r]) == LOW) m |= SWAP_AXES ? (1ULL << (c * 8 + r)) : (1ULL << (r * 8 + c));
    digitalWrite(COL_PINS[c], HIGH);
  }
  return m;
}

int ledIndex(int r, int c) {   // r: 0 = Spielerseite (unten), c: 0 = links (a)
  int x = c, y = RANK1_TOP ? r : 7 - r;         // y: 0 = oben
  if (!START_LEFT) x = 7 - x;
  if (!START_TOP)  y = 7 - y;
  int line = COLUMNWISE ? x : y;
  int pos  = COLUMNWISE ? y : x;
  if (SERPENTINE && (line & 1)) pos = 7 - pos;
  return line * 8 + pos;
}

void handleState() {
  String s; s.reserve(64);
  for (int i = 0; i < 64; i++) s += ((pressed >> i) & 1) ? '1' : '0';
  server.send(200, "text/plain", s);
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 8; i++) {
    pinMode(COL_PINS[i], OUTPUT); digitalWrite(COL_PINS[i], HIGH);
    pinMode(ROW_PINS[i], ROW_PINS[i] >= 34 ? INPUT : INPUT_PULLUP);
  }
  strip.begin(); strip.setBrightness(255); strip.clear(); strip.show();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WLAN");
  for (int i = 0; i < 30 && WiFi.status() != WL_CONNECTED; i++) { delay(500); Serial.print("."); }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("\nOeffne im Browser: http://"); Serial.println(WiFi.localIP());
  } else {
    WiFi.mode(WIFI_AP); WiFi.softAP("Schachbrett-Test");
    Serial.println("\nKein WLAN. Verbinde dich mit 'Schachbrett-Test' und oeffne http://192.168.4.1");
  }
  server.on("/", []() { server.send_P(200, "text/html", PAGE); });
  server.on("/s", handleState);
  server.begin();
}

void loop() {
  uint64_t m = scan();
  if (m != pressed) {
    pressed = m;
    for (int i = 0; i < 64; i++) if ((m >> i) & 1) { Serial.printf("gedrueckt: %c%d\n", 'a' + (i & 7), (i >> 3) + 1); }
    if (LEDS_AN) {
      strip.clear();
      for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++)
        if ((m >> (r * 8 + c)) & 1) strip.setPixelColor(ledIndex(r, c), strip.Color(0, 255, 0));
      strip.show();
    }
  }
  server.handleClient();
}

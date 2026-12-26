// LED-Test: zeigt die Reihenfolge der LED-Kette. Bibliothek: Adafruit NeoPixel. Board: ESP32 Dev Module.
// Die erste LED der Kette leuchtet ROT, danach geht ein weisser Punkt LED fuer LED weiter (0,4 s pro LED).
// Dann beginnt es von vorn. Schau, wo ROT leuchtet und in welche Richtung der weisse Punkt wandert.
#include <Adafruit_NeoPixel.h>
const uint8_t LED_PIN = 23;
Adafruit_NeoPixel strip(64, LED_PIN, NEO_GRB + NEO_KHZ800);

void setup() {
  strip.begin(); strip.setBrightness(40); strip.clear(); strip.show();
}

void loop() {
  for (int i = 0; i < 64; i++) {
    strip.clear();
    strip.setPixelColor(0, strip.Color(255, 0, 0));
    if (i > 0) strip.setPixelColor(i, strip.Color(255, 255, 255));
    strip.show();
    delay(400);
  }
}

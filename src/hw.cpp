#include "hw.h"
#include <SPI.h>
#include <XPT2046_Touchscreen.h>

TFT_eSPI tft;

// Touch controller is on its own SPI bus on the CYD
#define XPT_IRQ  36
#define XPT_MOSI 32
#define XPT_MISO 39
#define XPT_CLK  25
#define XPT_CS   33
static SPIClass touchSpi(VSPI);
static XPT2046_Touchscreen ts(XPT_CS, XPT_IRQ);

// Raw touch range (adjust if taps land in the wrong spot)
#define TS_MINX 200
#define TS_MAXX 3700
#define TS_MINY 240
#define TS_MAXY 3800

#define LED_R 4
#define LED_G 16
#define LED_B 17
#define LDR_PIN 34
#define BL_CH 0
#define SPK_PIN 26
#define SPK_CH 2

static uint8_t blLevel = 255;

namespace hw {

void begin() {
  // Backlight via PWM
  ledcSetup(BL_CH, 5000, 8);
  ledcAttachPin(TFT_BL, BL_CH);
  setBacklight(255);

  tft.init();
  tft.setRotation(1);           // landscape 320x240, USB on the right
  tft.fillScreen(C_BG);

  touchSpi.begin(XPT_CLK, XPT_MISO, XPT_MOSI, XPT_CS);
  ts.begin(touchSpi);
  ts.setRotation(1);

  pinMode(LED_R, OUTPUT); pinMode(LED_G, OUTPUT); pinMode(LED_B, OUTPUT);
  led(0, 0, 0);

  ledcSetup(SPK_CH, 2000, 8);
  ledcAttachPin(SPK_PIN, SPK_CH);
  ledcWrite(SPK_CH, 0);

  analogSetPinAttenuation(LDR_PIN, ADC_0db);
  pinMode(LDR_PIN, INPUT);
}

bool touch(int16_t& x, int16_t& y) {
  if (!ts.tirqTouched() || !ts.touched()) return false;
  TS_Point p = ts.getPoint();
  if (p.z < 200) return false;
  x = constrain(map(p.x, TS_MINX, TS_MAXX, 0, 319), 0, 319);
  y = constrain(map(p.y, TS_MINY, TS_MAXY, 0, 239), 0, 239);
  return true;
}

void setBacklight(uint8_t level) { blLevel = level; ledcWrite(BL_CH, level); }
uint8_t backlight() { return blLevel; }

int ldrRaw() {
  long sum = 0;
  for (int i = 0; i < 8; i++) sum += analogRead(LDR_PIN);
  return sum / 8;
}

// The RGB LED is active-LOW
void led(uint8_t r, uint8_t g, uint8_t b) {
  digitalWrite(LED_R, r ? LOW : HIGH);
  digitalWrite(LED_G, g ? LOW : HIGH);
  digitalWrite(LED_B, b ? LOW : HIGH);
}

static int beepsLeft = 0, beepFreq = 2000, beepMs = 150;
static bool beepOn = false;
static unsigned long beepAt = 0;

void beep(int count, int freq, int ms) {
  beepsLeft = count; beepFreq = freq; beepMs = ms; beepOn = false; beepAt = 0;
}

void tick() {
  if (!beepsLeft && !beepOn) return;
  unsigned long now = millis();
  if (now < beepAt) return;
  if (beepOn) { ledcWriteTone(SPK_CH, 0); beepOn = false; beepAt = now + beepMs; }
  else if (beepsLeft) { ledcWriteTone(SPK_CH, beepFreq); beepOn = true; beepsLeft--; beepAt = now + beepMs; }
}

} // namespace hw

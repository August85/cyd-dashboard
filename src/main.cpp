// CYD Info Dashboard - ESP32-2432S028R
// Swipe left/right to change pages, tap for page actions.
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <time.h>
#include "config.h"
#include "hw.h"
#include "Page.h"
#include "pages/ClockPage.h"
#include "pages/WeatherPage.h"
#include "pages/JsonPage.h"
#include "pages/ActionsPage.h"

// ---- Pages (add your own here) ----
static ClockPage   clockPage;
static WeatherPage weatherPage;
static JsonPage    jsonPage;
static ActionsPage actionsPage;
static Page* PAGES[] = { &clockPage, &weatherPage, &jsonPage, &actionsPage };
static const int NUM_PAGES = sizeof(PAGES) / sizeof(PAGES[0]);

static int current = 0;
static bool needRedraw = true;
static unsigned long lastInteraction = 0;
static bool screenOff = false;
static unsigned long wokeAt = 0;

// ---------- header bar ----------
static void drawHeader() {
  tft.fillRect(0, 0, 320, PAGE_Y - 2, 0x18E3);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_FG);
  tft.drawString(PAGES[current]->title(), 8, 14, 2);
  // page dots
  int x0 = 160 - (NUM_PAGES - 1) * 7;
  for (int i = 0; i < NUM_PAGES; i++)
    (i == current ? tft.fillCircle(x0 + i * 14, 14, 4, C_ACCENT) : tft.drawCircle(x0 + i * 14, 14, 4, C_DIM));
  // wifi + small clock
  tft.fillCircle(312, 14, 4, WiFi.status() == WL_CONNECTED ? C_GOOD : C_BAD);
  struct tm t;
  if (getLocalTime(&t, 0)) {
    char b[8]; strftime(b, sizeof(b), CLOCK_24H ? "%H:%M" : "%I:%M", &t);
    tft.setTextDatum(MR_DATUM); tft.setTextColor(C_DIM);
    tft.drawString(b, 302, 14, 2);
  }
}

static void showPage(int idx) {
  current = (idx + NUM_PAGES) % NUM_PAGES;
  needRedraw = true;
}

// ---------- automations ----------
static void autoBrightness() {
  static unsigned long last = 0;
  static float smooth = BRIGHT_MAX;
  if (millis() - last < 500) return;
  last = millis();

  // Night mode: screen off between NIGHT_START_H and NIGHT_END_H (tap wakes for 30 s)
  struct tm t;
  bool night = false;
  if (NIGHT_OFF && getLocalTime(&t, 0)) {
    night = NIGHT_START_H > NIGHT_END_H ? (t.tm_hour >= NIGHT_START_H || t.tm_hour < NIGHT_END_H)
                                        : (t.tm_hour >= NIGHT_START_H && t.tm_hour < NIGHT_END_H);
  }
  if (night && millis() - wokeAt > 30000) {
    if (!screenOff) { hw::setBacklight(0); screenOff = true; }
    return;
  }
  screenOff = false;

  int target = BRIGHT_MAX;
  if (AUTO_DIM) {
    int raw = hw::ldrRaw();
    target = map(constrain(raw, LDR_BRIGHT_RAW, LDR_DARK_RAW), LDR_BRIGHT_RAW, LDR_DARK_RAW, BRIGHT_MAX, BRIGHT_MIN);
  }
  smooth += (target - smooth) * 0.3f;
  hw::setBacklight((uint8_t)smooth);
}

// ---------- touch / swipe ----------
static void handleTouch() {
  static bool down = false;
  static int16_t sx, sy, lx, ly;
  int16_t x, y;
  if (hw::touch(x, y)) {
    if (!down) { down = true; sx = x; sy = y; }
    lx = x; ly = y;
    return;
  }
  if (!down) return;
  down = false;                           // finger lifted
  lastInteraction = millis();
  if (screenOff) { wokeAt = millis(); screenOff = false; hw::setBacklight(BRIGHT_MAX); return; }
  wokeAt = millis();
  int dx = lx - sx, dy = ly - sy;
  if (abs(dx) > 60 && abs(dx) > abs(dy)) showPage(current + (dx < 0 ? 1 : -1));
  else if (sy < PAGE_Y) showPage(current + (sx > 160 ? 1 : -1));   // tap header to change page
  else PAGES[current]->onTap(sx, sy);
}

// ---------- Wi-Fi ----------
static void configModeCallback(WiFiManager* wm) {
  tft.fillScreen(C_BG);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(C_ACCENT); tft.drawString("Wi-Fi setup", 160, 30, 4);
  tft.setTextColor(C_FG);
  tft.drawString("1. On your phone, join Wi-Fi:", 160, 80, 2);
  tft.setTextColor(TFT_YELLOW); tft.drawString(wm->getConfigPortalSSID(), 160, 102, 4);
  tft.setTextColor(C_FG);
  tft.drawString("2. A setup page opens (or go to", 160, 140, 2);
  tft.drawString("http://192.168.4.1 )", 160, 160, 2);
  tft.drawString("3. Pick your network + password", 160, 185, 2);
}

void setup() {
  Serial.begin(115200);
  hw::begin();
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_FG);
  tft.drawString("Connecting to Wi-Fi...", 160, 120, 4);

  WiFiManager wm;
  wm.setAPCallback(configModeCallback);
  wm.setConfigPortalTimeout(300);
  // Hold the screen while powering on to re-run Wi-Fi setup
  int16_t x, y;
  if (hw::touch(x, y)) wm.resetSettings();
  if (!wm.autoConnect("CYD-Setup")) ESP.restart();

  configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");
  for (int i = 0; i < NUM_PAGES; i++) PAGES[i]->begin();
  tft.fillScreen(C_BG);
  lastInteraction = millis();
}

void loop() {
  handleTouch();
  autoBrightness();

  for (int i = 0; i < NUM_PAGES; i++)
    if (PAGES[i]->update(i == current) && i == current) needRedraw = true;

  if (AUTO_ROTATE_SEC > 0 && millis() - lastInteraction > AUTO_ROTATE_SEC * 1000UL) {
    lastInteraction = millis();
    showPage(current + 1);
  }

  // refresh the header clock once a minute
  static int lastHeaderMin = -1; struct tm t;
  if (getLocalTime(&t, 0) && t.tm_min != lastHeaderMin) { lastHeaderMin = t.tm_min; drawHeader(); }

  if (needRedraw) {
    needRedraw = false;
    drawHeader();
    clearContent();
    PAGES[current]->draw();
  }

  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastTry = 0;
    if (millis() - lastTry > 15000) { lastTry = millis(); WiFi.reconnect(); }
  }
  delay(10);
}

// CYD Info Dashboard - ESP32-2432S028R
// Home screen of tiles; tap a tile to open it, tap "< Home" (top-left) to go back.
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <time.h>
#include "config.h"
#include "settings.h"
#include "hw.h"
#include "web.h"
#include "heart.h"
#include "Page.h"
#include "pages/HomePage.h"
#include "pages/HealthPage.h"
#include "pages/TimerPage.h"
#include "pages/ClockPage.h"
#include "pages/WeatherPage.h"
#include "pages/JsonPage.h"
#include "pages/ActionsPage.h"
#include "pages/SettingsPage.h"

// ---- Pages: each one gets a tile on the home screen, in this order (max 8 fit) ----
static HealthPage   healthPage;
static TimerPage    timerPage;
static ClockPage    clockPage;
static WeatherPage  weatherPage;
static JsonPage     jsonPage;
static ActionsPage  actionsPage;
static SettingsPage settingsPage;
static Page* PAGES[] = { &healthPage, &timerPage, &clockPage, &weatherPage, &jsonPage, &actionsPage, &settingsPage };
static const int NUM_PAGES = sizeof(PAGES) / sizeof(PAGES[0]);
static HomePage homePage(PAGES, NUM_PAGES);

static Page* current = &homePage;
static bool needRedraw = true;
static unsigned long lastInteraction = 0;
static bool screenOff = false;
static unsigned long wokeAt = 0;

namespace nav {
  void open(Page* p) {
    if (current != p) { current = p; needRedraw = true; }
    wokeAt = millis();                              // wake the screen for alerts
  }
  void home() { open(&homePage); }
  void redraw() { needRedraw = true; }
  bool isOpen(Page* p) { return current == p; }
}

// ---------- header bar ----------
static void drawHeader() {
  tft.fillRect(0, 0, 320, PAGE_Y - 2, 0x18E3);
  tft.setTextDatum(ML_DATUM);
  if (current == &homePage) {
    tft.setTextColor(C_FG); tft.drawString("Home", 10, 14, 2);
  } else {
    tft.setTextColor(C_ACCENT); tft.drawString("< Home", 8, 14, 2);
    tft.setTextDatum(MC_DATUM); tft.setTextColor(C_FG);
    tft.drawString(current->title(), 160, 14, 2);
  }
  tft.fillCircle(312, 14, 4, WiFi.status() == WL_CONNECTED ? C_GOOD : C_BAD);
  struct tm t;
  if (getLocalTime(&t, 0)) {
    char b[10]; strftime(b, sizeof(b), S.clock24 ? "%H:%M" : "%I:%M %p", &t);
    tft.setTextDatum(MR_DATUM); tft.setTextColor(C_DIM);
    tft.drawString(b, 302, 14, 2);
  }
}

// ---------- automations ----------
static void autoBrightness() {
  static unsigned long last = 0;
  static float smooth = BRIGHT_MAX;
  if (millis() - last < 500) return;
  last = millis();

  // Night mode: screen off between nightStart and nightEnd (tap wakes for 30 s)
  struct tm t;
  bool night = false;
  if (S.nightOff && getLocalTime(&t, 0)) {
    night = S.nightStart > S.nightEnd ? (t.tm_hour >= S.nightStart || t.tm_hour < S.nightEnd)
                                      : (t.tm_hour >= S.nightStart && t.tm_hour < S.nightEnd);
  }
  if (night && millis() - wokeAt > 30000) {
    if (!screenOff) { hw::setBacklight(0); screenOff = true; }
    return;
  }
  screenOff = false;

  int target = BRIGHT_MAX;
  if (S.autoDim && S.ldrDark != S.ldrBright) {
    int raw = hw::ldrRaw();
    int lo = min(S.ldrBright, S.ldrDark), hi = max(S.ldrBright, S.ldrDark);
    target = map(constrain(raw, lo, hi), S.ldrBright, S.ldrDark, BRIGHT_MAX, S.brightMin);
  }
  smooth += (target - smooth) * 0.3f;
  hw::setBacklight((uint8_t)smooth);
}

// ---------- touch ----------
static void handleTouch() {
  static bool down = false;
  static int16_t sx, sy;
  int16_t x, y;
  if (hw::touch(x, y)) {
    if (!down) { down = true; sx = x; sy = y; }
    return;
  }
  if (!down) return;
  down = false;                           // finger lifted -> it's a tap
  lastInteraction = millis();
  if (screenOff) { wokeAt = millis(); screenOff = false; hw::setBacklight(BRIGHT_MAX); return; }
  wokeAt = millis();
  if (sy < PAGE_Y) { if (sx < 110) nav::home(); return; }
  current->onTap(sx, sy);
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
  settings::load();
  hw::begin();
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_FG);
  tft.drawString("Connecting to Wi-Fi...", 160, 120, 4);
  tft.setTextColor(C_DIM); tft.drawString("v" FW_VERSION, 160, 150, 2);

  WiFi.setHostname(HOSTNAME);
  WiFiManager wm;
  wm.setAPCallback(configModeCallback);
  wm.setConfigPortalTimeout(300);
  // Hold the screen while powering on to re-run Wi-Fi setup
  int16_t x, y;
  if (hw::touch(x, y)) wm.resetSettings();
  if (!wm.autoConnect("CYD-Setup")) ESP.restart();
  // Note: Wi-Fi modem sleep must stay ON when Bluetooth is used, or the ESP32 aborts and reboots.

  configTzTime(S.tz.c_str(), "pool.ntp.org", "time.google.com");
  web::begin();
  // If the last boot crashed, skip Bluetooth this time so the display stays usable
  if (esp_reset_reason() == ESP_RST_PANIC) Serial.println("Last boot crashed: Bluetooth disabled for this boot");
  else heart::begin();
  for (int i = 0; i < NUM_PAGES; i++) PAGES[i]->begin();

  tft.fillScreen(C_BG);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(C_DIM);
  tft.drawString("Settings: http://" HOSTNAME ".local", 160, 110, 2);
  tft.drawString("or http://" + WiFi.localIP().toString(), 160, 130, 2);
  delay(1500);
  lastInteraction = millis();
}

void loop() {
  hw::tick();
  web::loop();
  handleTouch();
  autoBrightness();

  if (current == &homePage) homePage.update(true);
  for (int i = 0; i < NUM_PAGES; i++) {
    hw::tick(); web::loop(); handleTouch();         // stay responsive between slow fetches
    if (PAGES[i]->update(PAGES[i] == current) && PAGES[i] == current) needRedraw = true;
  }

  // refresh the header clock once a minute
  static int lastHeaderMin = -1; struct tm t;
  if (getLocalTime(&t, 0) && t.tm_min != lastHeaderMin) { lastHeaderMin = t.tm_min; drawHeader(); }

  if (needRedraw) {
    needRedraw = false;
    drawHeader();
    clearContent();
    current->draw();
  }

  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastTry = 0;
    if (millis() - lastTry > 15000) { lastTry = millis(); WiFi.reconnect(); }
  }
  delay(5);
}

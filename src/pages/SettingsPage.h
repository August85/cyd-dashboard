#pragma once
#include "../Page.h"
#include "../settings.h"
#include "../config.h"
#include "../libre.h"
#include "../heart.h"
#include <WiFi.h>
#include <WiFiManager.h>

// On-device info + a few controls. Full settings live at http://cyd.local
class SettingsPage : public Page {
  unsigned long lastCheck = 0;
public:
  const char* title() override { return "Settings"; }
  uint16_t color() override { return C_DIM; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    for (int a = 0; a < 360; a += 45) {
      float r = a * DEG_TO_RAD;
      tft.fillCircle(cx + cos(r) * 12, cy + sin(r) * 12, 4, c);
    }
    tft.fillCircle(cx, cy, 11, c); tft.fillCircle(cx, cy, 5, C_BG);
  }

  bool update(bool visible) override {
    if (!visible || millis() - lastCheck < 5000) return false;
    lastCheck = millis();
    return true;
  }

  void draw() override {
    tft.setTextDatum(TL_DATUM);
    int y = PAGE_Y + 8;
    auto line = [&](const char* k, const String& v, uint16_t c = C_FG) {
      tft.setTextColor(C_DIM, C_BG); tft.drawString(k, 10, y, 2);
      tft.setTextColor(c, C_BG); tft.drawString(v, 105, y, 2); y += 21;
    };
    line("Web settings", "http://" HOSTNAME ".local", TFT_YELLOW);
    line("or", "http://" + WiFi.localIP().toString(), TFT_YELLOW);
    line("Wi-Fi", WiFi.SSID() + "  (" + String(WiFi.RSSI()) + " dBm)");
    line("Glucose", libre::data.ok ? String("OK") : libre::data.error.substring(0, 30), libre::data.ok ? C_GOOD : C_BAD);
    line("Heart rate", heart::status().substring(0, 30), heart::connected() ? C_GOOD : C_BAD);
    line("Firmware", FW_VERSION);
    drawButton(10, 168, 95, 40, S.sound ? "Sound on" : "Sound off", C_ACCENT, S.sound);
    drawButton(112, 168, 95, 40, "Restart", C_DIM);
    drawButton(214, 168, 96, 40, "Reset Wi-Fi", C_BAD);
  }

  void onTap(int16_t x, int16_t y) override {
    if (y < 168 || y > 208) return;
    if (x < 107) { S.sound = !S.sound; settings::save(); if (S.sound) hw::beep(1); nav::redraw(); }
    else if (x < 210) ESP.restart();
    else { WiFiManager wm; wm.resetSettings(); ESP.restart(); }
  }
};

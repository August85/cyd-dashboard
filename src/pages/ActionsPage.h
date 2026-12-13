#pragma once
#include "../Page.h"
#include "../config.h"
#include "../net.h"
#include <WiFi.h>

// Grid of buttons that call webhooks (config.h ACTIONS)
class ActionsPage : public Page {
  static constexpr int NA = sizeof(ACTIONS) / sizeof(ACTIONS[0]);
  static constexpr int N = NA < 4 ? NA : 4;
  String status = "Tap a button";
  uint16_t statusColor = C_DIM;
  unsigned long lastFooter = 0;

  void rect(int i, int& x, int& y, int& w, int& h) {
    w = 145; h = 65;
    x = 10 + (i % 2) * 155;
    y = PAGE_Y + 8 + (i / 2) * 75;
  }

public:
  const char* title() override { return "Actions"; }
  uint16_t color() override { return 0xF81F; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    tft.fillTriangle(cx + 3, cy - 15, cx - 9, cy + 2, cx + 1, cy + 2, c);
    tft.fillTriangle(cx - 1, cy - 2, cx + 9, cy - 2, cx - 3, cy + 15, c);
  }

  bool update(bool visible) override {
    if (visible && millis() - lastFooter > 1000) { lastFooter = millis(); drawFooter(); }
    return false;
  }

  void draw() override {
    for (int i = 0; i < N; i++) drawButton(i, false);
    drawFooter();
  }

  void onTap(int16_t tx, int16_t ty) override {
    for (int i = 0; i < N; i++) {
      int x, y, w, h; rect(i, x, y, w, h);
      if (tx >= x && tx < x + w && ty >= y && ty < y + h) {
        drawButton(i, true);
        hw::led(0, 0, 1);
        int code = net::request(ACTIONS[i].method, ACTIONS[i].url, ACTIONS[i].body);
        bool ok = code >= 200 && code < 300;
        hw::led(!ok, ok, 0);
        status = String(ACTIONS[i].label) + (ok ? ": OK " : ": failed ") + String(code);
        statusColor = ok ? C_GOOD : C_BAD;
        drawButton(i, false);
        drawFooter();
        delay(400);
        hw::led(0, 0, 0);
        return;
      }
    }
  }

private:
  void drawButton(int i, bool pressed) {
    int x, y, w, h; rect(i, x, y, w, h);
    tft.fillRoundRect(x, y, w, h, 10, pressed ? C_ACCENT : 0x2945);
    tft.drawRoundRect(x, y, w, h, 10, C_ACCENT);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(C_FG);
    tft.drawString(ACTIONS[i].label, x + w / 2, y + h / 2, 4);
  }
  void drawFooter() {
    tft.setTextDatum(TL_DATUM);
    tft.fillRect(0, 196, 320, 44, C_BG);
    tft.setTextColor(statusColor, C_BG);
    tft.drawString(status, 10, 200, 2);
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString("Light sensor: " + String(hw::ldrRaw()) + "   Backlight: " + String(hw::backlight()) + "   IP: " + WiFi.localIP().toString(), 10, 220, 2);
  }
};

#pragma once
#include "../Page.h"
#include "../config.h"
#include "../settings.h"
#include <time.h>

class ClockPage : public Page {
  int lastMin = -1, lastSec = -1;
public:
  const char* title() override { return "Clock"; }
  uint16_t color() override { return 0xFD20; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    tft.drawCircle(cx, cy, 14, c); tft.drawCircle(cx, cy, 13, c);
    tft.drawLine(cx, cy, cx, cy - 9, c); tft.drawLine(cx, cy, cx + 7, cy + 3, c);
  }

  bool update(bool visible) override {
    if (!visible) return false;
    struct tm t; if (!getLocalTime(&t, 0)) return false;
    if (t.tm_min != lastMin) { lastMin = t.tm_min; lastSec = t.tm_sec; return true; }
    if (t.tm_sec != lastSec) { lastSec = t.tm_sec; drawSeconds(t); }
    return false;
  }

  void draw() override {
    struct tm t;
    if (!getLocalTime(&t, 0)) {
      tft.setTextDatum(MC_DATUM); tft.setTextColor(C_DIM, C_BG);
      tft.drawString("Waiting for time...", 160, 130, 4);
      return;
    }
    char buf[32];
    int h = t.tm_hour;
    if (!S.clock24) { h = h % 12; if (h == 0) h = 12; }
    snprintf(buf, sizeof(buf), "%02d:%02d", h, t.tm_min);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(C_FG, C_BG);
    tft.drawString(buf, 150, 105, 7);
    if (!S.clock24) { tft.setTextColor(C_DIM, C_BG); tft.drawString(t.tm_hour < 12 ? "AM" : "PM", 295, 85, 4); }
    strftime(buf, sizeof(buf), "%A", &t);
    tft.setTextColor(C_ACCENT, C_BG); tft.drawString(buf, 160, 170, 4);
    strftime(buf, sizeof(buf), "%d %B %Y", &t);
    tft.setTextColor(C_DIM, C_BG); tft.drawString(buf, 160, 205, 4);
    drawSeconds(t);
  }

private:
  void drawSeconds(struct tm& t) {
    // thin progress bar for seconds
    int w = map(t.tm_sec, 0, 59, 0, 280);
    tft.fillRect(20, 140, w, 3, C_ACCENT);
    tft.fillRect(20 + w, 140, 280 - w, 3, 0x2104);
  }
};

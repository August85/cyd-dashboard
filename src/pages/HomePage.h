#pragma once
#include "../Page.h"

// Grid of tiles, one per page
class HomePage : public Page {
  Page** pages; int n;
  String shown[12];
  unsigned long lastInfo = 0;
  static const int COLS = 3, TW = 101, TH = 98, GAP = 4;

  void tileRect(int i, int& x, int& y) { x = GAP + (i % COLS) * (TW + GAP); y = PAGE_Y + 4 + (i / COLS) * (TH + GAP + 2); }

public:
  HomePage(Page** p, int count) : pages(p), n(min(count, 12)) {}
  const char* title() override { return "Home"; }

  bool update(bool visible) override {
    if (!visible || millis() - lastInfo < 2000) return false;
    lastInfo = millis();
    for (int i = 0; i < n; i++) { String s = pages[i]->tileInfo(); if (s != shown[i]) drawInfo(i, s); }
    return false;
  }

  void draw() override {
    for (int i = 0; i < n; i++) {
      int x, y; tileRect(i, x, y);
      uint16_t c = pages[i]->color();
      tft.fillRoundRect(x, y, TW, TH, 10, 0x18E3);
      tft.drawRoundRect(x, y, TW, TH, 10, c);
      pages[i]->drawIcon(x + TW / 2, y + 30, c);
      tft.setTextDatum(TC_DATUM); tft.setTextColor(C_FG);
      tft.drawString(pages[i]->title(), x + TW / 2, y + 56, 2);
      shown[i] = "\x01";
      drawInfo(i, pages[i]->tileInfo());
    }
  }

  void onTap(int16_t tx, int16_t ty) override {
    for (int i = 0; i < n; i++) {
      int x, y; tileRect(i, x, y);
      if (hit(tx, ty, x, y, TW, TH)) { nav::open(pages[i]); return; }
    }
  }

private:
  void drawInfo(int i, const String& s) {
    shown[i] = s;
    int x, y; tileRect(i, x, y);
    tft.fillRect(x + 4, y + 75, TW - 8, 18, 0x18E3);
    tft.setTextDatum(TC_DATUM); tft.setTextColor(pages[i]->color(), 0x18E3);
    tft.drawString(s, x + TW / 2, y + 76, 2);
  }
};

#pragma once
#include "hw.h"

// Content area below the header bar
#define PAGE_Y 30
#define PAGE_H (240 - PAGE_Y)

// To add a page: subclass Page, then add an instance to PAGES[] in main.cpp.
// It automatically gets a tile on the home screen.
class Page {
public:
  virtual ~Page() {}
  virtual const char* title() = 0;
  virtual uint16_t color() { return C_ACCENT; }          // tile colour
  // Draw a ~32x32 icon centred on (cx, cy) for the home screen tile
  virtual void drawIcon(int cx, int cy, uint16_t c) { tft.fillCircle(cx, cy, 12, c); }
  // Optional short live text shown on the home tile (e.g. "112 ->")
  virtual String tileInfo() { return ""; }
  virtual void begin() {}                 // called once at boot
  // Called every loop, also while another page is shown (so data stays fresh).
  // Return true if the page needs to be redrawn.
  virtual bool update(bool visible) { return false; }
  virtual void draw() = 0;                // draw the content area (already cleared)
  virtual void onTap(int16_t x, int16_t y) {}
};

// Navigation helpers (implemented in main.cpp)
namespace nav {
  void home();
  void open(Page* p);
  void redraw();
  bool isOpen(Page* p);
}

// Small helpers
inline void clearContent() { tft.fillRect(0, PAGE_Y, 320, PAGE_H, C_BG); }

// A simple rounded button
inline void drawButton(int x, int y, int w, int h, const String& label, uint16_t col, bool filled = false, int font = 2) {
  tft.fillRoundRect(x, y, w, h, 8, filled ? col : 0x2124);
  tft.drawRoundRect(x, y, w, h, 8, col);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(filled ? C_BG : C_FG);
  tft.drawString(label, x + w / 2, y + h / 2, font);
}
inline bool hit(int16_t tx, int16_t ty, int x, int y, int w, int h) {
  return tx >= x && tx < x + w && ty >= y && ty < y + h;
}

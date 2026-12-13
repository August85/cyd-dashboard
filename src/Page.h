#pragma once
#include "hw.h"

// Content area below the header bar
#define PAGE_Y 30
#define PAGE_H (240 - PAGE_Y)

// To add a page: subclass Page, then add an instance to PAGES[] in main.cpp.
class Page {
public:
  virtual ~Page() {}
  virtual const char* title() = 0;
  virtual void begin() {}                 // called once at boot
  // Called every loop, also while another page is shown (so data stays fresh).
  // Return true if the page needs to be redrawn.
  virtual bool update(bool visible) { return false; }
  virtual void draw() = 0;                // draw the content area (already cleared)
  virtual void onTap(int16_t x, int16_t y) {}
};

// Small helper: fill the content area
inline void clearContent() { tft.fillRect(0, PAGE_Y, 320, PAGE_H, C_BG); }

#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>

// Shared hardware for the CYD
extern TFT_eSPI tft;

namespace hw {
  void begin();
  // Touch: returns true while the screen is pressed, with screen coords.
  bool touch(int16_t& x, int16_t& y);
  void setBacklight(uint8_t level);   // 0..255
  uint8_t backlight();
  int  ldrRaw();                      // light sensor raw reading
  void led(uint8_t r, uint8_t g, uint8_t b);  // onboard RGB LED (on/off per channel)
  // Speaker (GPIO26): play `count` beeps of `ms` length at `freq` Hz, without blocking.
  void beep(int count = 1, int freq = 2000, int ms = 150);
  void tick();                        // call from loop()
}

// Colours used across pages
#define C_BG     TFT_BLACK
#define C_FG     TFT_WHITE
#define C_DIM    0x7BEF   // grey
#define C_ACCENT 0x05FF   // cyan-blue
#define C_GOOD   0x07E0
#define C_BAD    0xF800

#pragma once
#include "../Page.h"
#include "../settings.h"
#include <time.h>
#include <Preferences.h>

// Desk activity timer: Focus / Break countdowns and a stopwatch, big digits, beeps when done
class TimerPage : public Page {
  enum Mode { FOCUS, BREAK, STOPWATCH };
  enum State { IDLE, RUNNING, PAUSED, DONE };
  Mode mode = FOCUS; State state = IDLE;
  long targetSec = 0;          // countdown length
  long elapsedMs = 0;          // time accumulated before the current run
  unsigned long startedAt = 0; // millis() when current run started
  int sessions = 0; long focusedSec = 0; int day = -1;
  long lastShown = -1;
  String banner;

  // Layout
  static const int MODE_Y = PAGE_Y + 4, MODE_H = 30;
  static const int DIG_Y = PAGE_Y + 44;
  static const int BAR_Y = PAGE_Y + 126;
  static const int BTN_Y = PAGE_Y + 138, BTN_H = 44;

public:
  const char* title() override { return "Timer"; }
  uint16_t color() override { return C_GOOD; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    tft.fillRect(cx - 4, cy - 16, 8, 4, c);
    tft.drawCircle(cx, cy + 2, 13, c); tft.drawCircle(cx, cy + 2, 12, c);
    tft.drawLine(cx, cy + 2, cx + 6, cy - 5, c); tft.drawLine(cx + 1, cy + 2, cx + 7, cy - 5, c);
  }
  String tileInfo() override {
    if (state == IDLE) return "";
    return fmt(displaySec()) + (state == PAUSED ? " ||" : "");
  }

  void begin() override { setMode(FOCUS); load(); }

  bool update(bool visible) override {
    rollDay();
    if (state == RUNNING && mode != STOPWATCH && elapsedSec() >= targetSec) finish();
    if (visible) {
      long s = displaySec();
      if (s != lastShown) { lastShown = s; drawDigits(); drawBar(); }
    }
    return false;
  }

  void draw() override {
    const char* names[] = {"Focus", "Break", "Stopwatch"};
    for (int i = 0; i < 3; i++) {
      String label = names[i];
      if (i == FOCUS) label += " " + String(S.focusMin);
      if (i == BREAK) label += " " + String(S.breakMin);
      drawButton(6 + i * 104, MODE_Y, 100, MODE_H, label, modeColor((Mode)i), mode == i);
    }
    lastShown = -1;
    drawDigits(); drawBar(); drawButtons(); drawFooter();
  }

  void onTap(int16_t x, int16_t y) override {
    if (y >= MODE_Y && y < MODE_Y + MODE_H) {
      int i = constrain((x - 6) / 104, 0, 2);
      setMode((Mode)i); nav::redraw(); return;
    }
    if (y >= BTN_Y && y < BTN_Y + BTN_H) {
      if (x < 120) startPause();
      else if (x < 210) reset();
      else if (x < 265) adjust(-5);
      else adjust(+5);
      drawButtons(); drawDigits(); drawBar(); drawFooter();
      return;
    }
    if (y >= DIG_Y && y < BAR_Y) { startPause(); drawButtons(); drawFooter(); }   // tap digits = start/pause
  }

  // For the web page
  String status() { return String(state == RUNNING ? "running" : state == PAUSED ? "paused" : state == DONE ? "done" : "idle"); }

private:
  uint16_t modeColor(Mode m) { return m == FOCUS ? C_GOOD : m == BREAK ? 0x3D7F : TFT_ORANGE; }

  long elapsedSec() {
    long ms = elapsedMs + (state == RUNNING ? (long)(millis() - startedAt) : 0);
    return ms / 1000;
  }
  long displaySec() {
    if (mode == STOPWATCH) return elapsedSec();
    return max(0L, targetSec - elapsedSec());
  }

  void setMode(Mode m) {
    mode = m; state = IDLE; elapsedMs = 0; banner = "";
    targetSec = (m == FOCUS ? S.focusMin : m == BREAK ? S.breakMin : 0) * 60L;
    lastShown = -1;
  }

  void startPause() {
    if (state == RUNNING) { elapsedMs += millis() - startedAt; state = PAUSED; }
    else if (state == DONE) { setMode(mode); startedAt = millis(); state = RUNNING; }
    else { startedAt = millis(); state = RUNNING; banner = ""; hw::beep(1, 3000, 40); }
  }
  void reset() { setMode(mode); }
  void adjust(int minutes) {
    if (mode == STOPWATCH) return;
    targetSec = max(60L, targetSec + minutes * 60L);
    if (state == DONE) state = PAUSED;
    lastShown = -1;
  }

  void finish() {
    elapsedMs = targetSec * 1000L; state = DONE;
    if (mode == FOCUS) { sessions++; focusedSec += targetSec; save(); }
    if (S.sound) hw::beep(mode == FOCUS ? 6 : 3, mode == FOCUS ? 2200 : 1600, 180);
    hw::led(0, 1, 0);
    // Flash the screen so it's noticed
    nav::open(this);
    for (int i = 0; i < 2; i++) { tft.invertDisplay(true); delay(150); tft.invertDisplay(false); delay(150); }
    hw::led(0, 0, 0);
    Mode next = mode == FOCUS ? BREAK : FOCUS;
    String msg = mode == FOCUS ? "Done! Take a break" : "Break over - back to it";
    if (mode != STOPWATCH) { setMode(next); banner = msg; }
    nav::redraw();
  }

  // Today's totals are kept in flash, so restarts and Wi-Fi updates don't lose them
  int savedDay = -1;
  void load() {
    Preferences p; p.begin("timer", true);
    savedDay = p.getInt("day", -1); sessions = p.getInt("sessions", 0); focusedSec = p.getLong("focused", 0);
    p.end();
  }
  void save() {
    Preferences p; p.begin("timer", false);
    p.putInt("day", savedDay); p.putInt("sessions", sessions); p.putLong("focused", focusedSec);
    p.end();
  }
  void rollDay() {
    struct tm t;
    if (!getLocalTime(&t, 0) || t.tm_yday == day) return;
    int today = t.tm_yday + (t.tm_year % 100) * 1000;    // unique per day
    if (day == -1 && savedDay == today) { day = t.tm_yday; return; }   // same day as saved stats: keep them
    if (day != -1 || savedDay != today) { sessions = 0; focusedSec = 0; }
    day = t.tm_yday; savedDay = today; save();
  }

  static String fmt(long s) {
    char b[12];
    if (s >= 6000) snprintf(b, sizeof(b), "%ld:%02ld:%02ld", s / 3600, (s / 60) % 60, s % 60);
    else snprintf(b, sizeof(b), "%02ld:%02ld", s / 60, s % 60);
    return b;
  }

  void drawDigits() {
    long s = displaySec();
    uint16_t c = state == PAUSED ? C_DIM : state == RUNNING ? modeColor(mode) : C_FG;
    tft.setTextDatum(TC_DATUM);
    tft.setTextColor(c, C_BG);
    String t = fmt(s);
    if (t.length() > 5) { tft.fillRect(0, DIG_Y, 320, 78, C_BG); tft.drawString(t, 160, DIG_Y + 14, 7); }
    else { tft.setTextPadding(300); tft.drawString(t, 160, DIG_Y, 8); tft.setTextPadding(0); }
  }

  void drawBar() {
    tft.fillRect(10, BAR_Y, 300, 5, 0x2104);
    if (mode == STOPWATCH || targetSec <= 0) return;
    int w = (long)300 * min(elapsedSec(), targetSec) / targetSec;
    tft.fillRect(10, BAR_Y, w, 5, modeColor(mode));
  }

  void drawButtons() {
    String sp = state == RUNNING ? "Pause" : state == PAUSED ? "Resume" : "Start";
    drawButton(6, BTN_Y, 110, BTN_H, sp, modeColor(mode), true, 4);
    drawButton(122, BTN_Y, 84, BTN_H, "Reset", C_DIM, false, 4);
    drawButton(212, BTN_Y, 49, BTN_H, "-5", C_DIM, false, 4);
    drawButton(266, BTN_Y, 49, BTN_H, "+5", C_DIM, false, 4);
  }

  void drawFooter() {
    tft.fillRect(0, 222, 320, 18, C_BG);
    tft.setTextDatum(TC_DATUM);
    if (banner.length()) { tft.setTextColor(TFT_YELLOW, C_BG); tft.drawString(banner, 160, 223, 2); return; }
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString("Today: " + String(sessions) + " sessions, " + String(focusedSec / 3600) + "h " + String((focusedSec / 60) % 60) + "m focused", 160, 223, 2);
  }
};

#pragma once
#include "../Page.h"
#include "../settings.h"
#include "../libre.h"
#include "../heart.h"

// Glucose (LibreLinkUp, fetched by the display) + live heart rate (Bluetooth, e.g. WHOOP broadcast)
class HealthPage : public Page {
  unsigned long lastAlert = 0, lastHr = 0;
  int shownBpm = -1;

public:
  const char* title() override { return "Health"; }
  uint16_t color() override { return 0xF8A6; }
  void drawIcon(int cx, int cy, uint16_t c) override { heartIcon(cx, cy, 8, c); }
  String tileInfo() override {
    String s;
    if (libre::data.ok) s += String(libre::data.mgdl);
    if (heart::bpm()) s += (s.length() ? "  " : "") + String(heart::bpm()) + "bpm";
    return s;
  }

  bool update(bool visible) override {
    heart::loop();
    bool fresh = libre::loop();
    if (fresh) glucoseAlert();
    if (visible && millis() - lastHr > 1000) { lastHr = millis(); drawHeart(false); }
    return fresh && visible;
  }

  void onTap(int16_t, int16_t) override { libre::refreshNow(); }

  void draw() override {
    // ---------- glucose (left) ----------
    const libre::Data& g = libre::data;
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_DIM, C_BG); tft.drawString("GLUCOSE", 10, PAGE_Y + 4, 2);
    if (g.ok) {
      uint16_t col = gColor(g.mgdl);
      int age = libre::ageMinutes();
      tft.setTextColor(age > 15 ? C_DIM : col, C_BG);
      int w = tft.drawString(String(g.mgdl), 10, PAGE_Y + 24, 6);
      drawTrend(10 + w + 22, PAGE_Y + 48, g.trend, col);
      tft.setTextColor(age > 15 ? C_BAD : C_DIM, C_BG);
      tft.drawString("mg/dL  " + (age <= 0 ? String("now") : String(age) + " min ago"), 10, PAGE_Y + 76, 2);
      drawSpark(8, PAGE_Y + 100, 148, 98, g.hist, g.histN, true);
      tft.setTextDatum(BR_DATUM); tft.setTextColor(C_DIM); tft.drawString("12h", 156, 238, 1);
    } else {
      wrapped(g.error.length() ? g.error : String("Loading..."), 10, PAGE_Y + 30, 145);
    }
    tft.drawFastVLine(162, PAGE_Y + 4, PAGE_H - 8, 0x2104);
    shownBpm = -1;
    drawHeart(true);
  }

private:
  // ---------- heart rate (right), redrawn every second ----------
  void drawHeart(bool full) {
    int b = heart::bpm();
    static unsigned long lastSearchDraw = 0;
    if (!full && b == shownBpm && b) { pulse(); return; }
    if (!full && !b && shownBpm == 0 && millis() - lastSearchDraw < 5000) return;
    lastSearchDraw = millis();
    shownBpm = b;
    tft.fillRect(164, PAGE_Y, 156, PAGE_H, C_BG);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_DIM, C_BG); tft.drawString("HEART RATE", 170, PAGE_Y + 4, 2);
    if (!b) {
      wrapped(heart::connected() ? "Connected, waiting for data..." :
              heart::status() + " Turn on Broadcast Heart Rate in the WHOOP app.", 170, PAGE_Y + 30, 145);
      if (!heart::connected()) {
        tft.setTextColor(C_DIM, C_BG); tft.drawString("Nearby:", 170, PAGE_Y + 140, 2);
        wrapped(heart::nearby(), 170, PAGE_Y + 158, 145);
      }
      return;
    }
    tft.setTextColor(C_FG, C_BG);
    int w = tft.drawString(String(b), 170, PAGE_Y + 24, 6);
    tft.setTextColor(C_DIM, C_BG); tft.drawString("bpm", 170 + w + 6, PAGE_Y + 52, 2);
    pulse();
    int hrv = heart::hrv();
    tft.setTextColor(C_DIM, C_BG); tft.drawString("HRV", 170, PAGE_Y + 82, 2);
    tft.setTextColor(C_FG, C_BG); tft.drawString(hrv ? String(hrv) + " ms" : String("--"), 202, PAGE_Y + 80, 4);
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString("Today " + String(heart::todayMin()) + "-" + String(heart::todayMax()) + " bpm", 170, PAGE_Y + 108, 2);
    int h[60]; int n = heart::history(h, 60);
    drawSpark(168, PAGE_Y + 130, 146, 60, h, n, false);
    String name = heart::status(); if (name.length() > 22) name = name.substring(0, 22);
    tft.setTextDatum(BL_DATUM); tft.setTextColor(C_DIM, C_BG); tft.drawString(name, 170, 239, 1);
    tft.setTextDatum(BR_DATUM); tft.drawString("10m", 316, 239, 1);
  }

  void pulse() {
    static bool on = false; on = !on;
    tft.fillRect(290, PAGE_Y + 22, 28, 26, C_BG);
    heartIcon(303, PAGE_Y + 36, on ? 6 : 5, TFT_RED);
  }

  static void heartIcon(int cx, int cy, int r, uint16_t c) {
    tft.fillCircle(cx - r * 3 / 4, cy - r / 2, r, c); tft.fillCircle(cx + r * 3 / 4, cy - r / 2, r, c);
    tft.fillTriangle(cx - r * 7 / 4, cy - r / 8, cx + r * 7 / 4, cy - r / 8, cx, cy + r * 15 / 8, c);
  }

  // Automation: beep + LED when glucose is out of range (at most every 15 min)
  void glucoseAlert() {
    const libre::Data& g = libre::data;
    if (!g.ok || libre::ageMinutes() > 15) return;
    bool low = g.mgdl < S.glucoseLow, high = g.mgdl > S.glucoseHigh;
    if (!low && !high) { hw::led(0, 0, 0); return; }
    if (lastAlert && millis() - lastAlert < 15UL * 60000UL) return;
    lastAlert = millis();
    if (S.sound) hw::beep(low ? 4 : 2, low ? 2600 : 1500, 120);
    hw::led(1, high, 0);
    nav::open(this);
  }

  uint16_t gColor(int v) {
    if (v < S.glucoseLow) return C_BAD;
    if (v > S.glucoseHigh) return TFT_ORANGE;
    return C_GOOD;
  }

  void drawTrend(int cx, int cy, int t, uint16_t c) {
    static const int ang[] = {0, 90, 45, 0, -45, -90};
    if (t < 1 || t > 5) return;
    float a = ang[t] * DEG_TO_RAD, dx = cos(a), dy = sin(a);
    int x1 = cx - dx * 14, y1 = cy - dy * 14, x2 = cx + dx * 14, y2 = cy + dy * 14;
    for (int o = -2; o <= 2; o++) tft.drawLine(x1 - dy * o, y1 + dx * o, x2 - dy * o, y2 + dx * o, c);
    float px = -dy, py = dx;
    tft.fillTriangle(x2 + dx * 6, y2 + dy * 6, x2 - dx * 6 + px * 9, y2 - dy * 6 + py * 9, x2 - dx * 6 - px * 9, y2 - dy * 6 - py * 9, c);
  }

  void drawSpark(int x, int y, int w, int h, const int* v, int n, bool glucose) {
    if (n < 2) return;
    int lo = 1000, hi = 0;
    for (int i = 0; i < n; i++) { lo = min(lo, v[i]); hi = max(hi, v[i]); }
    if (glucose) { lo = min(lo, S.glucoseLow) - 10; hi = max(hi, S.glucoseHigh) + 10; }
    else { lo -= 5; hi += 5; }
    if (hi <= lo) hi = lo + 1;
    auto Y = [&](int val) { return y + h - 1 - (long)(constrain(val, lo, hi) - lo) * (h - 1) / (hi - lo); };
    if (glucose) tft.fillRect(x, Y(S.glucoseHigh), w, Y(S.glucoseLow) - Y(S.glucoseHigh), 0x0120);
    for (int i = 1; i < n; i++) {
      int x0 = x + (long)(i - 1) * (w - 1) / (n - 1), x1 = x + (long)i * (w - 1) / (n - 1);
      uint16_t c = glucose ? gColor(v[i]) : 0xF8A6;
      tft.drawLine(x0, Y(v[i - 1]), x1, Y(v[i]), c);
      tft.drawLine(x0, Y(v[i - 1]) + 1, x1, Y(v[i]) + 1, c);
    }
  }

  void wrapped(const String& s, int x, int y, int w) {
    tft.setTextDatum(TL_DATUM); tft.setTextColor(C_DIM, C_BG);
    String line, word; int yy = y;
    String t = s + " ";
    for (unsigned i = 0; i < t.length(); i++) {
      if (t[i] == ' ') {
        if (tft.textWidth(line + word, 2) > w) { tft.drawString(line, x, yy, 2); yy += 18; line = ""; }
        line += word + " "; word = "";
      } else word += t[i];
    }
    if (line.length()) tft.drawString(line, x, yy, 2);
  }
};

#pragma once
#include "../Page.h"
#include "../net.h"
#include "../settings.h"

// Glucose (FreeStyle Libre via LibreLinkUp) + Whoop, both served by the Mac helper
class HealthPage : public Page {
  bool haveG = false, haveW = false, fetchedOnce = false;
  String gErr, wErr;
  int mgdl = 0, trend = 0, ageMin = 0;
  int hist[48]; int histN = 0;
  float recovery = -1, hrv = -1, rhr = -1, spo2 = -1, sleepPerf = -1, sleepHours = -1, strain = -1, kcal = -1;
  unsigned long lastFetch = 0, lastAlert = 0;

public:
  const char* title() override { return "Health"; }
  uint16_t color() override { return 0xF8A6; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    tft.fillCircle(cx - 6, cy - 4, 8, c); tft.fillCircle(cx + 6, cy - 4, 8, c);
    tft.fillTriangle(cx - 14, cy - 1, cx + 14, cy - 1, cx, cy + 15, c);
  }
  String tileInfo() override {
    String s;
    if (haveG) s += String(mgdl) + " ";
    if (haveW && recovery >= 0) s += String((int)recovery) + "%";
    return s;
  }

  bool update(bool visible) override {
    if (lastFetch && millis() - lastFetch < (fetchedOnce ? 60000UL : 15000UL)) return false;
    lastFetch = millis();
    fetch();
    glucoseAlert();
    return true;
  }

  void onTap(int16_t, int16_t) override { lastFetch = 0; }

  void draw() override {
    // ---------- glucose (left) ----------
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_DIM, C_BG); tft.drawString("GLUCOSE", 10, PAGE_Y + 4, 2);
    if (haveG) {
      uint16_t col = gColor(mgdl);
      tft.setTextColor(col, C_BG);
      int w = tft.drawString(String(mgdl), 10, PAGE_Y + 24, 6);
      drawTrend(10 + w + 22, PAGE_Y + 48, trend, col);
      tft.setTextColor(ageMin > 15 ? C_BAD : C_DIM, C_BG);
      tft.drawString("mg/dL  " + (ageMin <= 0 ? String("now") : String(ageMin) + " min ago"), 10, PAGE_Y + 76, 2);
      drawSpark(8, PAGE_Y + 100, 148, 100);
    } else {
      tft.setTextColor(C_DIM, C_BG);
      drawWrapped(gErr.length() ? gErr : String("Loading..."), 10, PAGE_Y + 30, 145);
    }

    tft.drawFastVLine(162, PAGE_Y + 4, PAGE_H - 8, 0x2104);

    // ---------- whoop (right) ----------
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_DIM, C_BG); tft.drawString("WHOOP", 170, PAGE_Y + 4, 2);
    if (!haveW) {
      drawWrapped(wErr.length() ? wErr : String("Loading..."), 170, PAGE_Y + 30, 145);
      return;
    }
    int cx = 205, cy = PAGE_Y + 62;
    uint16_t rc = recovery >= 67 ? C_GOOD : recovery >= 34 ? TFT_YELLOW : C_BAD;
    tft.drawArc(cx, cy, 30, 24, 30, 330, 0x2104, C_BG, false);
    if (recovery > 0) tft.drawArc(cx, cy, 30, 24, 30, 30 + (int)(recovery * 3), rc, C_BG, true);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(rc, C_BG);
    tft.drawString(recovery >= 0 ? String((int)recovery) + "%" : String("--"), cx, cy, 4);
    tft.setTextColor(C_DIM, C_BG); tft.drawString("recovery", cx, cy + 36, 1);

    metricRight("HRV", hrv >= 0 ? String((int)round(hrv)) : "--", 248, PAGE_Y + 26);
    metricRight("RHR", rhr >= 0 ? String((int)round(rhr)) : "--", 248, PAGE_Y + 62);

    int y = PAGE_Y + 112;
    row("Sleep", sleepPerf >= 0 ? String((int)sleepPerf) + "%  " + String(sleepHours, 1) + "h" : "--", y);
    row("Strain", strain >= 0 ? String(strain, 1) : "--", y + 24);
    row("SpO2", spo2 >= 0 ? String(spo2, 0) + "%" : "--", y + 48);
    row("Calories", kcal >= 0 ? String((int)kcal) : "--", y + 72);
  }

private:
  void fetch() {
    String url = net::bridgeUrl("/api/health");
    if (url.isEmpty()) { gErr = wErr = "Can't find the Mac helper (" + S.bridge + "). Check Settings."; haveG = haveW = false; return; }
    JsonDocument doc;
    if (!net::getJson(url, doc)) { gErr = wErr = "Mac helper not responding at " + S.bridge; return; }
    fetchedOnce = true;

    JsonObject g = doc["glucose"];
    haveG = !g.isNull() && g["mgdl"].is<int>();
    gErr = doc["glucose_error"] | "";
    if (haveG) {
      mgdl = g["mgdl"]; trend = g["trend"] | 3; ageMin = g["age_min"] | 0;
      histN = 0;
      for (JsonVariant v : g["history"].as<JsonArray>()) if (histN < 48) hist[histN++] = v.as<int>();
    }
    JsonObject w = doc["whoop"];
    haveW = !w.isNull();
    wErr = doc["whoop_error"] | "";
    if (haveW) {
      recovery = w["recovery"] | -1.0f; hrv = w["hrv"] | -1.0f; rhr = w["rhr"] | -1.0f; spo2 = w["spo2"] | -1.0f;
      sleepPerf = w["sleep_perf"] | -1.0f; sleepHours = w["sleep_hours"] | -1.0f;
      strain = w["strain"] | -1.0f; kcal = w["kcal"] | -1.0f;
    }
  }

  // Automation: beep + red/orange LED when glucose is out of range (at most every 15 min)
  void glucoseAlert() {
    if (!haveG || ageMin > 15) return;
    bool low = mgdl < S.glucoseLow, high = mgdl > S.glucoseHigh;
    if (!low && !high) { return; }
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
    // LibreLinkUp TrendArrow: 1 falling fast, 2 falling, 3 steady, 4 rising, 5 rising fast
    static const int ang[] = {0, 90, 45, 0, -45, -90};
    if (t < 1 || t > 5) return;
    float a = ang[t] * DEG_TO_RAD;
    float dx = cos(a), dy = sin(a);
    int x1 = cx - dx * 14, y1 = cy - dy * 14, x2 = cx + dx * 14, y2 = cy + dy * 14;
    for (int o = -2; o <= 2; o++) tft.drawLine(x1 - dy * o, y1 + dx * o, x2 - dy * o, y2 + dx * o, c);
    float px = -dy, py = dx;
    tft.fillTriangle(x2 + dx * 6, y2 + dy * 6, x2 - dx * 6 + px * 9, y2 - dy * 6 + py * 9, x2 - dx * 6 - px * 9, y2 - dy * 6 - py * 9, c);
  }

  void drawSpark(int x, int y, int w, int h) {
    if (histN < 2) return;
    int lo = 40, hi = 300;
    for (int i = 0; i < histN; i++) { lo = min(lo, hist[i] - 10); hi = max(hi, hist[i] + 10); }
    hi = min(hi, 400); lo = max(lo, 40);
    auto Y = [&](int v) { return y + h - 1 - (long)(constrain(v, lo, hi) - lo) * (h - 1) / (hi - lo); };
    tft.fillRect(x, Y(S.glucoseHigh), w, Y(S.glucoseLow) - Y(S.glucoseHigh), 0x0120);   // target band
    for (int i = 1; i < histN; i++) {
      int x0 = x + (long)(i - 1) * (w - 1) / (histN - 1), x1 = x + (long)i * (w - 1) / (histN - 1);
      tft.drawLine(x0, Y(hist[i - 1]), x1, Y(hist[i]), gColor(hist[i]));
      tft.drawLine(x0, Y(hist[i - 1]) + 1, x1, Y(hist[i]) + 1, gColor(hist[i]));
    }
    tft.setTextDatum(BR_DATUM); tft.setTextColor(C_DIM);
    tft.drawString("3h", x + w, y + h + 8, 1);
  }

  void metricRight(const char* label, const String& v, int x, int y) {
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_DIM, C_BG); tft.drawString(label, x, y, 2);
    tft.setTextColor(C_FG, C_BG); tft.drawString(v, x + 30, y - 2, 4);
  }
  void row(const char* label, const String& v, int y) {
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_DIM, C_BG); tft.drawString(label, 170, y + 4, 2);
    tft.setTextDatum(TR_DATUM);
    tft.setTextColor(C_FG, C_BG); tft.drawString(v, 314, y, 4);
  }
  void drawWrapped(const String& s, int x, int y, int w) {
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

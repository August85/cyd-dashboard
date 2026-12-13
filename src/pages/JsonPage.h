#pragma once
#include "../Page.h"
#include "../config.h"
#include "../net.h"

// Shows one line per JSON_ITEMS entry in config.h
class JsonPage : public Page {
  static const int N = sizeof(JSON_ITEMS) / sizeof(JSON_ITEMS[0]);
  String values[N];
  unsigned long lastFetch = 0;
  bool fetched = false;

public:
  const char* title() override { return "Data"; }
  uint16_t color() override { return 0x07FF; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    tft.fillRect(cx - 13, cy + 2, 6, 12, c); tft.fillRect(cx - 3, cy - 6, 6, 20, c); tft.fillRect(cx + 7, cy - 13, 6, 27, c);
  }

  bool update(bool visible) override {
    unsigned long interval = fetched ? JSON_REFRESH_MIN * 60000UL : 30000UL;
    if (lastFetch && millis() - lastFetch < interval) return false;
    lastFetch = millis();
    fetchAll();
    return true;
  }

  void draw() override {
    int rowH = min(48, PAGE_H / max(N, 1));
    for (int i = 0; i < N; i++) {
      int y = PAGE_Y + 8 + i * rowH;
      tft.setTextDatum(ML_DATUM);
      tft.setTextColor(C_DIM, C_BG);
      tft.drawString(JSON_ITEMS[i].label, 12, y + rowH / 2 - 4, 4);
      tft.setTextDatum(MR_DATUM);
      tft.setTextColor(values[i].length() ? C_FG : C_DIM, C_BG);
      tft.drawString(values[i].length() ? values[i] : String("--"), 308, y + rowH / 2 - 4, 4);
      if (i < N - 1) tft.drawFastHLine(10, y + rowH - 2, 300, 0x2104);
    }
  }

  void onTap(int16_t, int16_t) override { lastFetch = 0; }  // tap = refresh now

private:
  void fetchAll() {
    bool any = false;
    for (int i = 0; i < N; i++) {
      // reuse the response if the previous item used the same URL
      static JsonDocument doc; static String docUrl;
      if (docUrl != JSON_ITEMS[i].url) {
        doc.clear(); docUrl = "";
        if (!net::getJson(JSON_ITEMS[i].url, doc)) continue;
        docUrl = JSON_ITEMS[i].url;
      }
      JsonVariantConst v = net::path(doc.as<JsonVariantConst>(), JSON_ITEMS[i].path);
      if (v.isNull()) { values[i] = "?"; continue; }
      String s;
      if (v.is<float>() && !v.is<long>()) {
        float f = v.as<float>();
        s = String(f, fabs(f) >= 1000 ? 0 : 2);
      } else s = v.as<String>();
      values[i] = s + JSON_ITEMS[i].suffix;
      any = true;
    }
    if (any) fetched = true;
  }
};

#pragma once
#include "../Page.h"
#include "../net.h"
#include "../settings.h"

// Live stats from the Mac helper (/api/mac)
class MacPage : public Page {
  bool have = false; String err = "Loading...";
  float cpu, ramPct, ramUsed, ramTotal, diskPct, diskFree, down, up, load1; int uptimeH;
  String host, topName[3]; float topCpu[3]; int topN = 0;
  unsigned long lastFetch = 0;

public:
  const char* title() override { return "Mac"; }
  uint16_t color() override { return 0xC618; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    tft.drawRoundRect(cx - 15, cy - 13, 30, 21, 3, c); tft.drawRoundRect(cx - 14, cy - 12, 28, 19, 3, c);
    tft.fillRect(cx - 3, cy + 8, 6, 4, c); tft.fillRect(cx - 9, cy + 12, 18, 3, c);
  }
  String tileInfo() override { return have ? "CPU " + String((int)cpu) + "%" : ""; }

  bool update(bool visible) override {
    unsigned long iv = visible ? 3000UL : 30000UL;
    if (lastFetch && millis() - lastFetch < iv) return false;
    lastFetch = millis();
    bool wasHave = have;
    fetch();
    if (visible && have && wasHave) { drawValues(); return false; }   // partial redraw, no flicker
    return true;
  }

  void draw() override {
    if (!have) {
      tft.setTextDatum(MC_DATUM); tft.setTextColor(C_DIM, C_BG);
      tft.drawString(err, 160, 120, 2);
      return;
    }
    tft.setTextDatum(TL_DATUM); tft.setTextColor(C_DIM, C_BG);
    tft.drawString("CPU", 10, PAGE_Y + 10, 2);
    tft.drawString("RAM", 10, PAGE_Y + 40, 2);
    tft.drawString("Disk", 10, PAGE_Y + 70, 2);
    tft.drawFastHLine(10, PAGE_Y + 100, 300, 0x2104);
    tft.drawString("Top apps", 175, PAGE_Y + 108, 2);
    drawValues();
  }

private:
  void fetch() {
    String url = net::bridgeUrl("/api/mac");
    if (url.isEmpty()) { err = "Can't find the Mac helper. Check Settings."; have = false; return; }
    JsonDocument doc;
    if (!net::getJson(url, doc)) { err = "Mac helper not responding"; have = false; return; }
    cpu = doc["cpu"]; ramPct = doc["ram_pct"]; ramUsed = doc["ram_used_gb"]; ramTotal = doc["ram_total_gb"];
    diskPct = doc["disk_pct"]; diskFree = doc["disk_free_gb"];
    down = doc["net_down_kbps"]; up = doc["net_up_kbps"]; load1 = doc["load"][0]; uptimeH = doc["uptime_h"];
    host = doc["host"] | "Mac";
    topN = 0;
    for (JsonObject p : doc["top"].as<JsonArray>()) {
      if (topN >= 3) break;
      topName[topN] = p["name"] | "?"; topCpu[topN] = p["cpu"] | 0.0f; topN++;
    }
    have = true;
  }

  static String rate(float kbps) {
    if (kbps >= 1024) return String(kbps / 1024, 1) + " MB/s";
    return String((int)kbps) + " KB/s";
  }

  void bar(int y, float pct, const String& text) {
    uint16_t c = pct > 85 ? C_BAD : pct > 60 ? TFT_ORANGE : C_ACCENT;
    int w = constrain((int)(pct * 1.6), 0, 160);
    tft.fillRoundRect(50, y, 160, 16, 4, 0x2104);
    tft.fillRoundRect(50, y, max(w, 6), 16, 4, c);
    tft.setTextDatum(TL_DATUM); tft.setTextColor(C_FG, C_BG); tft.setTextPadding(95);
    tft.drawString(text, 218, y, 2);
    tft.setTextPadding(0);
  }

  void drawValues() {
    bar(PAGE_Y + 10, cpu, String((int)cpu) + "%  ld " + String(load1, 1));
    bar(PAGE_Y + 40, ramPct, String(ramUsed, 1) + "/" + String((int)ramTotal) + " GB");
    bar(PAGE_Y + 70, diskPct, String((int)diskFree) + " GB free");

    tft.setTextDatum(TL_DATUM); tft.setTextPadding(150);
    tft.setTextColor(C_GOOD, C_BG);  tft.drawString("v " + rate(down), 10, PAGE_Y + 110, 4);
    tft.setTextColor(0x3D7F, C_BG);  tft.drawString("^ " + rate(up), 10, PAGE_Y + 140, 4);
    tft.setTextColor(C_DIM, C_BG);   tft.drawString(host + "  up " + String(uptimeH / 24) + "d " + String(uptimeH % 24) + "h", 10, PAGE_Y + 178, 2);
    tft.setTextPadding(0);
    for (int i = 0; i < 3; i++) {
      int y = PAGE_Y + 130 + i * 22;
      tft.fillRect(175, y, 140, 20, C_BG);
      if (i >= topN) continue;
      String n = topName[i]; if (n.length() > 12) n = n.substring(0, 12);
      tft.setTextDatum(TL_DATUM); tft.setTextColor(C_FG, C_BG); tft.drawString(n, 175, y, 2);
      tft.setTextDatum(TR_DATUM); tft.setTextColor(C_DIM, C_BG); tft.drawString(String((int)topCpu[i]) + "%", 314, y, 2);
    }
  }
};

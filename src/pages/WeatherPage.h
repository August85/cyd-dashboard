#pragma once
#include "../Page.h"
#include "../config.h"
#include "../net.h"
#include "../settings.h"

class WeatherPage : public Page {
  bool have = false;
  unsigned long lastFetch = 0;
  uint32_t settingsVer = 0;
  float temp, feels, wind; int hum, code;
  float tmax[3], tmin[3]; int dcode[3]; String dname[3];

public:
  const char* title() override { return "Weather"; }
  uint16_t color() override { return TFT_YELLOW; }
  void drawIcon(int cx, int cy, uint16_t c) override {
    tft.fillCircle(cx - 4, cy - 4, 8, c);
    for (int a = 0; a < 360; a += 45) { float r = a * DEG_TO_RAD; tft.drawLine(cx - 4 + cos(r) * 11, cy - 4 + sin(r) * 11, cx - 4 + cos(r) * 14, cy - 4 + sin(r) * 14, c); }
    tft.fillCircle(cx + 3, cy + 7, 7, C_FG); tft.fillCircle(cx + 11, cy + 9, 5, C_FG); tft.fillRect(cx + 3, cy + 9, 9, 6, C_FG);
  }
  String tileInfo() override { return have ? String((int)round(temp)) + (S.unitsF ? "F" : "C") : ""; }

  bool update(bool visible) override {
    if (settingsVer != settings::version()) { settingsVer = settings::version(); lastFetch = 0; have = false; }
    unsigned long interval = (have ? WEATHER_REFRESH_MIN * 60000UL : 30000UL);
    if (lastFetch && millis() - lastFetch < interval) return false;
    lastFetch = millis();
    return fetch();
  }

  void draw() override {
    tft.setTextDatum(TL_DATUM);
    if (!have) {
      tft.setTextColor(C_DIM, C_BG); tft.drawString("Loading weather...", 20, 110, 4);
      return;
    }
    const char* unit = S.unitsF ? "F" : "C";
    // big temperature
    tft.setTextColor(C_FG, C_BG);
    int w = tft.drawString(String((int)round(temp)), 15, 40, 7);
    tft.drawCircle(15 + w + 8, 46, 5, C_FG);
    tft.drawString(unit, 15 + w + 16, 40, 4);
    // condition
    tft.setTextColor(codeColor(code), C_BG);
    tft.drawString(codeText(code), 15, 100, 4);
    tft.setTextColor(C_DIM, C_BG);
    tft.drawString(S.city, 15, 128, 2);
    // details right
    tft.setTextDatum(TR_DATUM);
    tft.setTextColor(C_FG, C_BG);
    tft.drawString("Feels " + String((int)round(feels)) + unit, 310, 45, 4);
    tft.drawString("Hum " + String(hum) + "%", 310, 72, 4);
    tft.drawString(String((int)round(wind)) + (S.unitsF ? " mph" : " km/h"), 310, 99, 2);
    // 3-day forecast
    tft.drawFastHLine(10, 150, 300, 0x2104);
    for (int i = 0; i < 3; i++) {
      int cx = 55 + i * 105;
      tft.setTextDatum(TC_DATUM);
      tft.setTextColor(C_ACCENT, C_BG); tft.drawString(dname[i], cx, 158, 2);
      tft.setTextColor(codeColor(dcode[i]), C_BG); tft.drawString(codeShort(dcode[i]), cx, 176, 2);
      tft.setTextColor(C_FG, C_BG);
      tft.drawString(String((int)round(tmax[i])) + " / " + String((int)round(tmin[i])), cx, 198, 4);
    }
  }

private:
  bool fetch() {
    String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(S.lat, 3) +
      "&longitude=" + String(S.lon, 3) +
      "&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code,wind_speed_10m"
      "&daily=temperature_2m_max,temperature_2m_min,weather_code&timezone=auto&forecast_days=3";
    if (S.unitsF) url += "&temperature_unit=fahrenheit&wind_speed_unit=mph";
    JsonDocument doc;
    if (!net::getJson(url, doc)) return false;
    JsonObject c = doc["current"];
    temp = c["temperature_2m"]; feels = c["apparent_temperature"];
    hum = c["relative_humidity_2m"]; code = c["weather_code"]; wind = c["wind_speed_10m"];
    static const char* DAYS[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
    for (int i = 0; i < 3; i++) {
      tmax[i] = doc["daily"]["temperature_2m_max"][i];
      tmin[i] = doc["daily"]["temperature_2m_min"][i];
      dcode[i] = doc["daily"]["weather_code"][i];
      const char* d = doc["daily"]["time"][i] | "2000-01-01";
      struct tm t = {}; t.tm_year = atoi(d) - 1900; t.tm_mon = atoi(d + 5) - 1; t.tm_mday = atoi(d + 8);
      mktime(&t);
      dname[i] = i == 0 ? "Today" : DAYS[t.tm_wday];
    }
    have = true;
    return true;
  }

  static const char* codeText(int c) {
    if (c == 0) return "Clear sky";
    if (c <= 2) return "Partly cloudy";
    if (c == 3) return "Overcast";
    if (c <= 48) return "Fog";
    if (c <= 57) return "Drizzle";
    if (c <= 67) return "Rain";
    if (c <= 77) return "Snow";
    if (c <= 82) return "Showers";
    if (c <= 86) return "Snow showers";
    return "Thunderstorm";
  }
  static const char* codeShort(int c) {
    if (c == 0) return "Clear";
    if (c <= 3) return "Cloudy";
    if (c <= 48) return "Fog";
    if (c <= 67) return "Rain";
    if (c <= 77) return "Snow";
    if (c <= 86) return "Showers";
    return "Storm";
  }
  static uint16_t codeColor(int c) {
    if (c == 0) return TFT_YELLOW;
    if (c <= 3) return 0xC618;
    if (c <= 48) return C_DIM;
    if (c <= 67 || (c >= 80 && c <= 82)) return 0x3D7F;
    if (c <= 86) return TFT_WHITE;
    return TFT_ORANGE;
  }
};

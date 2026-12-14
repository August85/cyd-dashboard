#include "settings.h"
#include "config.h"
#include <Preferences.h>
#include <time.h>

Settings S;
static Preferences prefs;
static uint32_t ver = 1;

namespace settings {

void load() {
  prefs.begin("cyd", true);
  S.tz         = prefs.getString("tz", TIMEZONE);
  S.city       = prefs.getString("city", WEATHER_CITY);
  S.lat        = prefs.getFloat("lat", WEATHER_LAT);
  S.lon        = prefs.getFloat("lon", WEATHER_LON);
  S.unitsF     = prefs.getBool("unitsF", WEATHER_UNITS_F);
  S.clock24    = prefs.getBool("clock24", CLOCK_24H);
  S.libreEmail = prefs.getString("lEmail", "");
  S.librePass  = prefs.getString("lPass", "");
  S.hrName     = prefs.getString("hrName", HR_DEVICE_NAME);
  S.hrAddr     = prefs.getString("hrAddr", HR_DEVICE_ADDR);
  S.autoDim    = prefs.getBool("autoDim", AUTO_DIM);
  S.ldrBright  = prefs.getInt("ldrB", LDR_BRIGHT_RAW);
  S.ldrDark    = prefs.getInt("ldrD", LDR_DARK_RAW);
  S.brightMin  = prefs.getInt("bMin", BRIGHT_MIN);
  S.nightOff   = prefs.getBool("night", NIGHT_OFF);
  S.nightStart = prefs.getInt("nStart", NIGHT_START_H);
  S.nightEnd   = prefs.getInt("nEnd", NIGHT_END_H);
  S.focusMin   = prefs.getInt("focus", TIMER_FOCUS_MIN);
  S.breakMin   = prefs.getInt("break", TIMER_BREAK_MIN);
  S.sound      = prefs.getBool("sound", true);
  S.glucoseLow = prefs.getInt("gLow", GLUCOSE_LOW);
  S.glucoseHigh= prefs.getInt("gHigh", GLUCOSE_HIGH);
  prefs.end();
}

void save() {
  prefs.begin("cyd", false);
  prefs.putString("tz", S.tz);
  prefs.putString("city", S.city);
  prefs.putFloat("lat", S.lat);
  prefs.putFloat("lon", S.lon);
  prefs.putBool("unitsF", S.unitsF);
  prefs.putBool("clock24", S.clock24);
  prefs.putString("lEmail", S.libreEmail);
  prefs.putString("lPass", S.librePass);
  prefs.putString("hrName", S.hrName);
  prefs.putString("hrAddr", S.hrAddr);
  prefs.putBool("autoDim", S.autoDim);
  prefs.putInt("ldrB", S.ldrBright);
  prefs.putInt("ldrD", S.ldrDark);
  prefs.putInt("bMin", S.brightMin);
  prefs.putBool("night", S.nightOff);
  prefs.putInt("nStart", S.nightStart);
  prefs.putInt("nEnd", S.nightEnd);
  prefs.putInt("focus", S.focusMin);
  prefs.putInt("break", S.breakMin);
  prefs.putBool("sound", S.sound);
  prefs.putInt("gLow", S.glucoseLow);
  prefs.putInt("gHigh", S.glucoseHigh);
  prefs.end();
  bump();
}

void applyTimezone() {
  setenv("TZ", S.tz.c_str(), 1);
  tzset();
}

uint32_t version() { return ver; }
void bump() { ver++; }

} // namespace settings

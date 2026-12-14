#pragma once
#include <Arduino.h>

// Runtime settings, editable from the web settings page (http://cyd.local).
// Stored in flash (NVS). Defaults come from config.h.
struct Settings {
  String tz;            // POSIX TZ string
  String city;
  float  lat, lon;
  bool   unitsF;
  bool   clock24;
  String libreEmail;    // LibreLinkUp follower login
  String librePass;
  String hrAddr;        // optional: heart-rate device address, e.g. e5:e5:fe:5a:29:58
  String hrName;        // optional: only connect to a heart-rate device whose name contains this
  bool   autoDim;
  int    ldrBright, ldrDark, brightMin;
  bool   nightOff;
  int    nightStart, nightEnd;
  int    focusMin, breakMin;
  bool   sound;
  int    glucoseLow, glucoseHigh;
};

extern Settings S;

namespace settings {
  void load();
  void save();
  void applyTimezone();
  uint32_t version();     // bumps every save, so pages can refetch
  void bump();
}

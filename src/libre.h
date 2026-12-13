#pragma once
#include <Arduino.h>

// FreeStyle Libre glucose via the LibreLinkUp follower API (same cloud feed as the LibreLinkUp app).
// Uses the follower login from the web settings page. Unofficial API: Abbott may change it.
namespace libre {
  struct Data {
    bool ok = false;
    int mgdl = 0;
    int trend = 0;              // 1 falling fast .. 3 steady .. 5 rising fast
    time_t at = 0;              // reading time (UTC epoch)
    int hist[64]; int histN = 0;  // last 12 h, oldest first
    int targetLow = 0, targetHigh = 0;
    String error;
  };
  extern Data data;
  bool configured();
  // Fetches when due (every 60 s). Returns true if new data arrived.
  bool loop();
  void refreshNow();
  void forget();               // drop the session (after login changes)
  int ageMinutes();
}

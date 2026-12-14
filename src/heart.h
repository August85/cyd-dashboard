#pragma once
#include <Arduino.h>

// Live heart rate over Bluetooth from any standard heart-rate broadcaster
// (WHOOP: app > Device settings > "Broadcast Heart Rate"; also Garmin, Polar, chest straps).
namespace heart {
  void begin();
  void loop();
  bool connected();
  int  bpm();                 // 0 if unknown
  unsigned long ageMs();      // since last beat report
  int  hrv();                 // RMSSD in ms from beat-to-beat intervals (last ~2 min), 0 if not available
  String status();            // "Searching...", device name, ...
  String nearby();            // names of Bluetooth devices seen in the last scan
  // Heart-rate history: one value every 10 s, oldest first
  int history(int* out, int max);
  int todayMin(); int todayMax();
}

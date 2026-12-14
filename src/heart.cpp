#include "heart.h"
#include "settings.h"
#include <NimBLEDevice.h>
#include <time.h>

namespace heart {

static const NimBLEUUID HR_SERVICE((uint16_t)0x180D);
static const NimBLEUUID HR_MEASUREMENT((uint16_t)0x2A37);

static NimBLEClient* client = nullptr;
static NimBLEAdvertisedDevice* found = nullptr;
static volatile bool scanning = false;
static volatile int curBpm = 0;
static volatile unsigned long lastBeat = 0;
static String devName;
static unsigned long lastScan = 0;
static bool started = false;

// Beat-to-beat (RR) intervals in ms, ring buffer
static const int RR_MAX = 120;
static volatile uint16_t rr[RR_MAX];
static volatile int rrHead = 0, rrCount = 0;
static volatile unsigned long rrLastAt = 0;

// HR history, one sample per 10 s, 10 minutes
static const int HIST = 60;
static int hist[HIST]; static int histN = 0;
static unsigned long lastSample = 0;
static int dayMin = 0, dayMax = 0, day = -1;

static void onNotify(NimBLERemoteCharacteristic*, uint8_t* d, size_t len, bool) {
  if (len < 2) return;
  uint8_t flags = d[0];
  size_t i = 1;
  int v;
  if (flags & 0x01) { if (len < 3) return; v = d[1] | (d[2] << 8); i = 3; } else { v = d[1]; i = 2; }
  if (flags & 0x08) i += 2;                       // energy expended present
  if (flags & 0x10) {                             // RR intervals, 1/1024 s
    for (; i + 1 < len; i += 2) {
      uint16_t raw = d[i] | (d[i + 1] << 8);
      uint16_t ms = (uint32_t)raw * 1000 / 1024;
      if (ms > 250 && ms < 2500) { rr[rrHead] = ms; rrHead = (rrHead + 1) % RR_MAX; if (rrCount < RR_MAX) rrCount++; rrLastAt = millis(); }
    }
  }
  if (v > 25 && v < 240) { curBpm = v; lastBeat = millis(); }
}

class ScanCB : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* dev) override {
    if (found || !dev->isAdvertisingService(HR_SERVICE)) return;
    String name = dev->getName().c_str();
    if (S.hrName.length() && name.indexOf(S.hrName) < 0) return;
    found = new NimBLEAdvertisedDevice(*dev);
    NimBLEDevice::getScan()->stop();
  }
};

static void scanDone(NimBLEScanResults) { scanning = false; }

class ClientCB : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient*) override { curBpm = 0; }
};

void begin() {
  started = true;
  NimBLEDevice::init("CYD");
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new ScanCB(), false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(50);
}

static bool connectTo(NimBLEAdvertisedDevice* dev) {
  if (!client) {
    client = NimBLEDevice::createClient();
    client->setClientCallbacks(new ClientCB(), false);
    client->setConnectTimeout(8);
  }
  if (!client->connect(dev)) return false;
  NimBLERemoteService* svc = client->getService(HR_SERVICE);
  NimBLERemoteCharacteristic* ch = svc ? svc->getCharacteristic(HR_MEASUREMENT) : nullptr;
  if (!ch || !ch->canNotify() || !ch->subscribe(true, onNotify)) { client->disconnect(); return false; }
  devName = dev->getName().c_str();
  if (devName.isEmpty()) devName = "Heart-rate sensor";
  return true;
}

void loop() {
  // daily min/max + 10 s history
  struct tm t;
  if (getLocalTime(&t, 0) && t.tm_yday != day) { day = t.tm_yday; dayMin = dayMax = 0; }
  if (millis() - lastSample >= 10000) {
    lastSample = millis();
    int b = bpm();
    if (b) {
      if (histN == HIST) { memmove(hist, hist + 1, sizeof(int) * (HIST - 1)); histN--; }
      hist[histN++] = b;
      if (!dayMin || b < dayMin) dayMin = b;
      if (b > dayMax) dayMax = b;
    }
  }

  if (!started) return;
  if (client && client->isConnected()) return;
  if (found) {
    NimBLEAdvertisedDevice* dev = found;
    bool ok = connectTo(dev);
    found = nullptr; delete dev;
    if (ok) return;
  }
  // (re)scan every 20 s for 5 s, in the background
  if (!scanning && millis() - lastScan > 20000UL) {
    lastScan = millis();
    scanning = true;
    if (!NimBLEDevice::getScan()->start(5, scanDone, false)) scanning = false;
  }
}

bool connected() { return client && client->isConnected(); }
int bpm() { return (connected() && millis() - lastBeat < 10000) ? curBpm : 0; }
unsigned long ageMs() { return millis() - lastBeat; }

int hrv() {
  if (rrCount < 20 || millis() - rrLastAt > 15000) return 0;
  // RMSSD over up to the last 120 beats (~2 min)
  double sum = 0; int n = 0;
  int count = rrCount, head = rrHead;
  for (int k = 1; k < count; k++) {
    int a = (head - k + RR_MAX) % RR_MAX, b = (head - k - 1 + RR_MAX) % RR_MAX;
    int diff = (int)rr[a] - (int)rr[b];
    if (abs(diff) > 300) continue;                 // skip artefacts
    sum += (double)diff * diff; n++;
  }
  return n >= 10 ? (int)round(sqrt(sum / n)) : 0;
}

String status() {
  if (!started) return "Bluetooth off (restart to retry)";
  if (connected()) return devName;
  return S.hrName.length() ? "Searching for " + S.hrName + "..." : String("Searching...");
}

int history(int* out, int max) {
  int n = min(max, histN);
  memcpy(out, hist + (histN - n), sizeof(int) * n);
  return n;
}
int todayMin() { return dayMin; }
int todayMax() { return dayMax; }

} // namespace heart

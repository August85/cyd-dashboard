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
static String skipAddr[8]; static int skipN = 0;      // devices that turned out to have no heart-rate service
// What the last scans saw (for the "Nearby" hint on screen)
static portMUX_TYPE seenMux = portMUX_INITIALIZER_UNLOCKED;
static String seenNames[6]; static int seenRssi[6]; static int seenN = 0; static int seenTotal = 0;
static const NimBLEUUID WHOOP_SVC("61080001-8d6d-82b8-614a-1c8cb0f8dcc6");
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

static bool contains(String hay, String needle) { hay.toLowerCase(); needle.toLowerCase(); return needle.length() && hay.indexOf(needle) >= 0; }

class ScanCB : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* dev) override {
    String name = dev->getName().c_str();
    String addr = dev->getAddress().toString().c_str();
    // remember named devices nearby, strongest first
    if (name.length()) {
      portENTER_CRITICAL(&seenMux);
      int i = 0; for (; i < seenN; i++) if (seenNames[i] == name) break;
      if (i == seenN) { seenTotal++; if (seenN < 6) { seenNames[seenN] = name; seenRssi[seenN] = dev->getRSSI(); seenN++; } }
      portEXIT_CRITICAL(&seenMux);
    }
    if (found) return;
    // Known address: take it, whatever it advertises
    if (S.hrAddr.length() && addr.equalsIgnoreCase(S.hrAddr)) {
      found = new NimBLEAdvertisedDevice(*dev);
      NimBLEDevice::getScan()->stop();
      return;
    }
    for (int i = 0; i < skipN; i++) if (skipAddr[i] == addr) return;
    bool hr = dev->isAdvertisingService(HR_SERVICE);
    bool whoop = contains(name, "whoop") || dev->isAdvertisingService(WHOOP_SVC);
    bool nameOk = S.hrName.isEmpty() ? true : contains(name, S.hrName);
    // Accept: a heart-rate broadcaster matching the name filter, or anything named like the filter / WHOOP
    if (!((hr && nameOk) || (S.hrName.length() && contains(name, S.hrName)) || (S.hrName.isEmpty() && whoop))) return;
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
  scan->setAdvertisedDeviceCallbacks(new ScanCB(), true);   // see scan responses too (they carry the name)
  scan->setDuplicateFilter(false);
  NimBLEDevice::setSecurityAuth(true, false, true);            // bond if the band asks for it
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(50);
}

static void ensureClient() {
  if (client) return;
  client = NimBLEDevice::createClient();
  client->setClientCallbacks(new ClientCB(), false);
  client->setConnectTimeout(5);
}

// After connecting: find Heart Rate (0x180D) / Measurement (0x2A37) and subscribe
static bool subscribeHr(const String& name, const NimBLEAddress& addr) {
  NimBLERemoteService* svc = client->getService(HR_SERVICE);
  NimBLERemoteCharacteristic* ch = svc ? svc->getCharacteristic(HR_MEASUREMENT) : nullptr;
  if (!ch || !ch->canNotify()) {
    Serial.printf("BLE: %s has no heart-rate service (is Broadcast Heart Rate on?)\n", name.c_str());
    if (skipN < 8 && !String(addr.toString().c_str()).equalsIgnoreCase(S.hrAddr)) skipAddr[skipN++] = addr.toString().c_str();
    client->disconnect(); return false;
  }
  if (!ch->subscribe(true, onNotify)) {
    client->secureConnection();
    if (!ch->subscribe(true, onNotify)) { client->disconnect(); return false; }
  }
  devName = name.length() ? name : String("Heart-rate sensor");
  return true;
}

// Connect straight to the saved address (WHOOP uses a fixed random-static address)
static bool connectByAddress() {
  ensureClient();
  NimBLEAddress a(std::string(S.hrAddr.c_str()), BLE_ADDR_RANDOM);
  if (!client->connect(a)) return false;
  return subscribeHr(devName.length() ? devName : String("WHOOP band"), a);
}

static bool connectTo(NimBLEAdvertisedDevice* dev) {
  ensureClient();
  if (!client->connect(dev)) return false;
  return subscribeHr(dev->getName().c_str(), dev->getAddress());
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
  // Every 30 s, if the scan hasn't found it, try the saved address directly (blocks up to ~5 s)
  static unsigned long lastDirect = 0;
  if (!scanning && S.hrAddr.length() >= 17 && millis() - lastDirect > 30000UL) {
    lastDirect = millis();
    if (connectByAddress()) return;
  }
  // (re)scan every 15 s for 5 s, in the background
  if (!scanning && millis() - lastScan > 15000UL) {
    lastScan = millis();
    portENTER_CRITICAL(&seenMux); seenN = 0; seenTotal = 0; portEXIT_CRITICAL(&seenMux);
    static unsigned long lastSkipReset = 0;
    if (millis() - lastSkipReset > 600000UL) { lastSkipReset = millis(); skipN = 0; }   // retry skipped devices every 10 min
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

String nearby() {
  String s;
  portENTER_CRITICAL(&seenMux);
  int n = seenN; String names[6]; int r[6];
  for (int i = 0; i < n; i++) { names[i] = seenNames[i]; r[i] = seenRssi[i]; }
  portEXIT_CRITICAL(&seenMux);
  for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (r[j] > r[i]) { std::swap(r[i], r[j]); std::swap(names[i], names[j]); }
  for (int i = 0; i < min(n, 3); i++) { if (i) s += ", "; s += names[i]; }
  return s.length() ? s : String("no named devices");
}

int history(int* out, int max) {
  int n = min(max, histN);
  memcpy(out, hist + (histN - n), sizeof(int) * n);
  return n;
}
int todayMin() { return dayMin; }
int todayMax() { return dayMax; }

} // namespace heart

#include "libre.h"
#include "settings.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include "mbedtls/sha256.h"

namespace libre {

Data data;
static String baseUrl = "https://api.libreview.io";
static String version = "4.16.0";
static String token, accountId, patientId;
static time_t tokenExpiry = 0;
static unsigned long lastFetch = 0, backoffUntil = 0;
static bool due = true;

bool configured() { return S.libreEmail.length() && S.librePass.length(); }
void refreshNow() { due = true; }
void forget() { backoffUntil = 0; token = ""; accountId = ""; patientId = ""; baseUrl = "https://api.libreview.io"; data = Data(); due = true; }

int ageMinutes() {
  time_t now = time(nullptr);
  if (!data.at || now < 100000) return 0;
  return max(0L, (long)(now - data.at) / 60);
}

// "12/13/2026 9:58:12 PM" (UTC) -> epoch
static time_t parseFactory(const char* s) {
  int mo, d, y, h, mi, se; char ap[3] = "";
  if (!s || sscanf(s, "%d/%d/%d %d:%d:%d %2s", &mo, &d, &y, &h, &mi, &se, ap) < 6) return 0;
  if (ap[0] == 'P' && h < 12) h += 12;
  if (ap[0] == 'A' && h == 12) h = 0;
  // days from civil (Howard Hinnant)
  y -= mo <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = y - era * 400;
  unsigned doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long days = era * 146097 + (long)doe - 719468;
  return (time_t)days * 86400 + h * 3600 + mi * 60 + se;
}

static String sha256hex(const String& in) {
  uint8_t out[32];
  mbedtls_sha256_ret((const unsigned char*)in.c_str(), in.length(), out, 0);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", out[i]);
  return String(hex);
}

// Make a request and parse the JSON reply (filtered). Returns HTTP status.
static int call(const String& path, const String& body, JsonDocument& doc, const char* filterJson) {
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http;
  http.setTimeout(15000);
  http.useHTTP10(true);
  if (!http.begin(client, baseUrl + path)) return -1;
  http.addHeader("product", "llu.ios");
  http.addHeader("version", version);
  http.addHeader("Accept", "application/json");
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Cache-Control", "no-cache");
  http.setUserAgent("Mozilla/5.0 (iPhone; CPU OS 17_4 like Mac OS X) AppleWebKit/536.26 (KHTML, like Gecko) Version/17.4 Mobile/10A5355d Safari/8536.25");
  if (token.length()) http.addHeader("Authorization", "Bearer " + token);
  if (accountId.length()) http.addHeader("Account-Id", accountId);
  int code = body.length() ? http.POST(body) : http.GET();
  if (code > 0) {
    JsonDocument filter; deserializeJson(filter, filterJson);
    DeserializationError e = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    if (e) Serial.printf("libre %s: JSON %s\n", path.c_str(), e.c_str());
  }
  http.end();
  return code;
}

static bool login() {
  token = ""; accountId = "";
  for (int i = 0; i < 4; i++) {
    JsonDocument body; body["email"] = S.libreEmail; body["password"] = S.librePass;
    String b; serializeJson(body, b);
    JsonDocument doc;
    int code = call("/llu/auth/login", b, doc,
      "{\"status\":true,\"error\":{\"message\":true},\"data\":{\"redirect\":true,\"region\":true,\"minimumVersion\":true,"
      "\"authTicket\":{\"token\":true,\"expires\":true},\"user\":{\"id\":true}}}");
    JsonObject d = doc["data"];
    if (d["minimumVersion"].is<const char*>()) { version = d["minimumVersion"].as<String>(); continue; }
    if (d["redirect"] == true && d["region"].is<const char*>()) { baseUrl = "https://api-" + d["region"].as<String>() + ".libreview.io"; continue; }
    int status = doc["status"] | -1;
    if (code == 429) { data.error = "LibreView asked to slow down, retrying later"; backoffUntil = millis() + 5 * 60000UL; return false; }
    if (status == 2) { data.error = "LibreLinkUp rejected the email or password"; backoffUntil = millis() + 30 * 60000UL; return false; }
    if (status == 4) { data.error = "Open the LibreLinkUp app once and accept the terms"; return false; }
    if (status != 0 || !d["authTicket"]["token"].is<const char*>()) {
      data.error = "LibreLinkUp login failed (" + String(code) + ") " + (doc["error"]["message"] | "");
      return false;
    }
    token = d["authTicket"]["token"].as<String>();
    tokenExpiry = d["authTicket"]["expires"] | (long)(time(nullptr) + 3600);
    accountId = sha256hex(d["user"]["id"].as<String>());
    return true;
  }
  data.error = "LibreLinkUp kept redirecting the login";
  return false;
}

static bool fetchGraph() {
  if (patientId.isEmpty()) {
    JsonDocument doc;
    int code = call("/llu/connections", "", doc, "{\"data\":[{\"patientId\":true}]}");
    if (code == 401) { token = ""; return false; }
    if (!doc["data"][0]["patientId"].is<const char*>()) { data.error = "This LibreLinkUp account isn't following anyone yet"; return false; }
    patientId = doc["data"][0]["patientId"].as<String>();
  }
  JsonDocument doc;
  int code = call("/llu/connections/" + patientId + "/graph", "", doc,
    "{\"status\":true,\"data\":{\"connection\":{\"targetLow\":true,\"targetHigh\":true,"
    "\"glucoseMeasurement\":{\"ValueInMgPerDl\":true,\"TrendArrow\":true,\"FactoryTimestamp\":true}},"
    "\"graphData\":[{\"ValueInMgPerDl\":true,\"FactoryTimestamp\":true}]}}");
  if (code == 401 || (doc["status"] | 0) == 2) { token = ""; data.error = "Session expired, logging in again"; return false; }
  if (code == 429) { data.error = "LibreView asked to slow down"; backoffUntil = millis() + 5 * 60000UL; return false; }
  if (code != 200) { data.error = "LibreView error " + String(code); return false; }

  JsonObject conn = doc["data"]["connection"];
  JsonObject m = conn["glucoseMeasurement"];
  if (!m["ValueInMgPerDl"].is<float>()) { data.error = "No current reading (sensor warming up?)"; return false; }
  data.mgdl = (int)round(m["ValueInMgPerDl"].as<float>());
  data.trend = m["TrendArrow"] | 3;
  data.at = parseFactory(m["FactoryTimestamp"]);
  data.targetLow = conn["targetLow"] | 0;
  data.targetHigh = conn["targetHigh"] | 0;
  data.histN = 0;
  JsonArray g = doc["data"]["graphData"];
  int n = g.size(), start = max(0, n - 63);
  for (int i = start; i < n; i++) data.hist[data.histN++] = (int)round(g[i]["ValueInMgPerDl"].as<float>());
  data.hist[data.histN++] = data.mgdl;
  data.ok = true;
  data.error = "";
  return true;
}

bool loop() {
  if (!configured() || WiFi.status() != WL_CONNECTED) {
    if (!configured()) data.error = "Add your LibreLinkUp follower login at http://cyd.local";
    return false;
  }
  if (millis() < backoffUntil) return false;
  if (!due && millis() - lastFetch < 60000UL) return false;
  due = false; lastFetch = millis();
  if (token.isEmpty() || (tokenExpiry && time(nullptr) > tokenExpiry - 120)) { if (!login()) return true; }
  if (!fetchGraph() && token.isEmpty() && login()) fetchGraph();
  return true;
}

} // namespace libre

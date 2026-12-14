#include "web.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include "settings.h"
#include "config.h"
#include "net.h"
#include "hw.h"
#include "libre.h"
#include "heart.h"

static WebServer server(80);

struct Zone { const char* name; const char* posix; };
static const Zone ZONES[] = {
  {"US Pacific (Los Angeles)", "PST8PDT,M3.2.0,M11.1.0"},
  {"US Mountain (Denver)", "MST7MDT,M3.2.0,M11.1.0"},
  {"US Arizona", "MST7"},
  {"US Central (Chicago)", "CST6CDT,M3.2.0,M11.1.0"},
  {"US Eastern (New York)", "EST5EDT,M3.2.0,M11.1.0"},
  {"Hawaii", "HST10"},
  {"UK (London)", "GMT0BST,M3.5.0/1,M10.5.0"},
  {"Central Europe (Berlin, Paris)", "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"India", "IST-5:30"},
  {"Singapore", "<+08>-8"},
  {"Japan", "JST-9"},
  {"Australia East (Sydney)", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
  {"UTC", "UTC0"},
};

static String esc(const String& s) {
  String o; for (char c : s) { if (c == '<') o += "&lt;"; else if (c == '"') o += "&quot;"; else if (c == '&') o += "&amp;"; else o += c; }
  return o;
}
static String urlEncode(const String& s) {
  String o; char b[4];
  for (unsigned char c : s) { if (isalnum(c) || c == '-' || c == '_' || c == '.') o += (char)c; else { snprintf(b, 4, "%%%02X", c); o += b; } }
  return o;
}

static const char* CSS =
  "<meta name=viewport content='width=device-width,initial-scale=1'>"
  "<style>body{font-family:-apple-system,system-ui,sans-serif;max-width:560px;margin:20px auto;padding:0 14px;background:#111;color:#eee}"
  "h1{font-size:22px}h2{font-size:16px;margin-top:26px;color:#5af}label{display:block;margin:10px 0 3px;color:#aaa;font-size:14px}"
  "input,select{width:100%;padding:9px;border-radius:8px;border:1px solid #444;background:#222;color:#eee;font-size:16px;box-sizing:border-box}"
  "input[type=checkbox]{width:auto;margin-right:8px}.row{display:flex;gap:10px}.row>div{flex:1}"
  "button{margin-top:22px;padding:12px 20px;border:0;border-radius:8px;background:#28f;color:#fff;font-size:16px}"
  "a{color:#5af}.note{color:#888;font-size:13px}</style>";

static String input(const char* name, const String& label, const String& value, const char* type = "text", const char* extra = "") {
  return "<label>" + label + "</label><input name='" + name + "' type='" + type + "' value=\"" + esc(value) + "\" " + extra + ">";
}
static String check(const char* name, const String& label, bool on) {
  return String("<label><input type=checkbox name='") + name + "'" + (on ? " checked" : "") + ">" + label + "</label>";
}

static void handleRoot() {
  String h = "<!doctype html><html><head><title>CYD settings</title>" + String(CSS) + "</head><body>";
  h += "<h1>Desk display settings</h1><form method=post action=/save>";
  h += "<h2>Location and time</h2>";
  h += input("city", "City (weather is looked up automatically)", S.city);
  h += "<div class=row><div>" + input("lat", "Latitude", String(S.lat, 4)) + "</div><div>" + input("lon", "Longitude", String(S.lon, 4)) + "</div></div>";
  h += "<p class=note>Leave lat/lon as is; they update when you change the city.</p>";
  h += "<label>Time zone</label><select name=tz>";
  bool found = false;
  for (auto& z : ZONES) { bool sel = S.tz == z.posix; found |= sel; h += "<option value=\"" + esc(z.posix) + "\"" + (sel ? " selected" : "") + ">" + z.name + "</option>"; }
  if (!found) h += "<option value=\"" + esc(S.tz) + "\" selected>Custom: " + esc(S.tz) + "</option>";
  h += "</select>";
  h += check("unitsF", "Fahrenheit and mph", S.unitsF);
  h += check("clock24", "24-hour clock", S.clock24);

  h += "<h2>Glucose (LibreLinkUp)</h2>";
  h += input("lEmail", "LibreLinkUp follower email", S.libreEmail, "email", "autocomplete=off");
  h += input("lPass", S.librePass.length() ? "Password (saved, leave blank to keep)" : "Password", "", "password", "autocomplete=new-password");
  h += "<p class=note>Status: " + esc(libre::data.ok ? String("OK, ") + libre::data.mgdl + " mg/dL" : libre::data.error) + "</p>";
  h += "<h2>Heart rate (Bluetooth)</h2>";
  h += input("hrName", "Device name contains (blank = first one found)", S.hrName);
  h += input("hrAddr", "Device address (optional, e.g. e5:e5:fe:5a:29:58)", S.hrAddr);
  h += "<p class=note>In the WHOOP app turn on Broadcast Heart Rate. Status: " + esc(heart::connected() ? "connected to " + heart::status() : heart::status()) + "</p>";
  h += "<div class=row><div>" + input("gLow", "Glucose low (mg/dL)", String(S.glucoseLow), "number") + "</div><div>" + input("gHigh", "Glucose high", String(S.glucoseHigh), "number") + "</div></div>";

  h += "<h2>Desk timer</h2>";
  h += "<div class=row><div>" + input("focus", "Focus minutes", String(S.focusMin), "number", "min=1 max=180") + "</div><div>" + input("break", "Break minutes", String(S.breakMin), "number", "min=1 max=60") + "</div></div>";
  h += check("sound", "Beep (timer, glucose alerts)", S.sound);

  h += "<h2>Screen</h2>";
  h += check("autoDim", "Auto-dim with the light sensor", S.autoDim);
  h += "<div class=row><div>" + input("ldrB", "Sensor value in bright room", String(S.ldrBright), "number") + "</div><div>" + input("ldrD", "Sensor value in dark room", String(S.ldrDark), "number") + "</div></div>";
  h += "<p class=note>Live sensor value now: " + String(hw::ldrRaw()) + "</p>";
  h += input("bMin", "Minimum brightness (0-255)", String(S.brightMin), "number", "min=0 max=255");
  h += check("night", "Screen off at night (tap to wake)", S.nightOff);
  h += "<div class=row><div>" + input("nStart", "Off from hour (0-23)", String(S.nightStart), "number", "min=0 max=23") + "</div><div>" + input("nEnd", "On at hour", String(S.nightEnd), "number", "min=0 max=23") + "</div></div>";

  h += "<button>Save</button></form>";
  h += "<h2>Firmware</h2><p>Version " FW_VERSION ". <a href=/update>Upload new firmware</a></p>";
  h += "</body></html>";
  server.send(200, "text/html", h);
}

static void geocode(const String& city) {
  JsonDocument doc;
  String url = "https://geocoding-api.open-meteo.com/v1/search?count=1&name=" + urlEncode(city);
  if (net::getJson(url, doc) && doc["results"][0]["latitude"].is<float>()) {
    S.lat = doc["results"][0]["latitude"];
    S.lon = doc["results"][0]["longitude"];
  }
}

static void handleSave() {
  auto arg = [](const char* n) { return server.arg(n); };
  String newCity = arg("city"); newCity.trim();
  float lat = arg("lat").toFloat(), lon = arg("lon").toFloat();
  bool cityChanged = newCity.length() && newCity != S.city;
  S.city = newCity.length() ? newCity : S.city;
  S.lat = lat; S.lon = lon;
  if (cityChanged) geocode(S.city);
  S.tz = arg("tz");
  S.unitsF = server.hasArg("unitsF");
  S.clock24 = server.hasArg("clock24");
  String email = arg("lEmail"); email.trim();
  String pass = arg("lPass");
  if (email != S.libreEmail || pass.length()) {
    S.libreEmail = email;
    if (pass.length()) S.librePass = pass;
    if (email.isEmpty()) S.librePass = "";
    libre::forget();
  }
  S.hrName = arg("hrName"); S.hrName.trim();
  S.hrAddr = arg("hrAddr"); S.hrAddr.trim(); S.hrAddr.toLowerCase();
  S.glucoseLow = arg("gLow").toInt(); S.glucoseHigh = arg("gHigh").toInt();
  S.focusMin = constrain(arg("focus").toInt(), 1, 180); S.breakMin = constrain(arg("break").toInt(), 1, 60);
  S.sound = server.hasArg("sound");
  S.autoDim = server.hasArg("autoDim");
  S.ldrBright = arg("ldrB").toInt(); S.ldrDark = arg("ldrD").toInt();
  S.brightMin = constrain(arg("bMin").toInt(), 0, 255);
  S.nightOff = server.hasArg("night");
  S.nightStart = constrain(arg("nStart").toInt(), 0, 23); S.nightEnd = constrain(arg("nEnd").toInt(), 0, 23);
  settings::save();
  settings::applyTimezone();
  server.sendHeader("Location", "/?saved=1");
  server.send(303);
}

static void handleUpdatePage() {
  String h = "<!doctype html><html><head><title>Firmware update</title>" + String(CSS) + "</head><body>";
  h += "<h1>Firmware update</h1><p>Current version " FW_VERSION ". Pick the <b>firmware.bin</b> file (not the merged one).</p>";
  h += "<form method=post action=/update enctype=multipart/form-data><input type=file name=fw accept=.bin><button>Upload and install</button></form>";
  h += "<p class=note>The display restarts when it's done (about 30 s). <a href=/>Back</a></p></body></html>";
  server.send(200, "text/html", h);
}

static void showUpdateScreen(const char* msg, uint16_t c) {
  tft.fillScreen(C_BG); tft.setTextDatum(MC_DATUM); tft.setTextColor(c);
  tft.drawString(msg, 160, 120, 4);
}

static void handleUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    showUpdateScreen("Updating firmware...", TFT_YELLOW);
    Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    Update.write(up.buf, up.currentSize);
    tft.fillRect(40, 150, min(240L, (long)(up.totalSize / 6000)), 6, C_ACCENT);   // ~1.4 MB image
  } else if (up.status == UPLOAD_FILE_END) {
    Update.end(true);
  }
}

static void handleUpdateDone() {
  bool ok = !Update.hasError();
  server.send(200, "text/html", String(CSS) + (ok ? "<h1>Updated. Restarting...</h1><p><a href=/>Back to settings</a> in a few seconds.</p>" : "<h1>Update failed</h1><a href=/update>Try again</a>"));
  showUpdateScreen(ok ? "Updated! Restarting..." : "Update failed", ok ? C_GOOD : C_BAD);
  delay(1000);
  if (ok) ESP.restart();
}

namespace web {

void begin() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpload);
  server.begin();

  // PlatformIO "Upload" over Wi-Fi: see env:cyd-ota in platformio.ini
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.onStart([]() { showUpdateScreen("Updating firmware...", TFT_YELLOW); });
  ArduinoOTA.onProgress([](unsigned int p, unsigned int t) { tft.fillRect(40, 150, (long)240 * p / t, 6, C_ACCENT); });
  ArduinoOTA.onEnd([]() { showUpdateScreen("Updated! Restarting...", C_GOOD); });
  ArduinoOTA.onError([](ota_error_t) { showUpdateScreen("Update failed", C_BAD); });
  ArduinoOTA.begin();   // also starts mDNS as cyd.local
  MDNS.addService("http", "tcp", 80);
}

void loop() {
  server.handleClient();
  ArduinoOTA.handle();
}

} // namespace web

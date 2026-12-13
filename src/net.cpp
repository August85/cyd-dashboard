#include "net.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

namespace net {

static bool beginHttp(HTTPClient& http, WiFiClient& plain, WiFiClientSecure& secure, const String& url) {
  http.setTimeout(8000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent("cyd-dashboard/1.0");
  if (url.startsWith("https")) {
    secure.setInsecure();          // skip cert checks: fine for a hobby display
    return http.begin(secure, url);
  }
  return http.begin(plain, url);
}

bool getJson(const String& url, JsonDocument& doc, const char* filterJson) {
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClient plain; WiFiClientSecure secure; HTTPClient http;
  if (!beginHttp(http, plain, secure, url)) return false;
  http.useHTTP10(true);            // no chunked encoding -> can stream-parse
  int code = http.GET();
  bool ok = false;
  if (code == 200) {
    DeserializationError err;
    if (filterJson) {
      JsonDocument filter; deserializeJson(filter, filterJson);
      err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    } else {
      err = deserializeJson(doc, http.getStream());
    }
    ok = !err;
    if (err) Serial.printf("JSON error %s for %s\n", err.c_str(), url.c_str());
  } else {
    Serial.printf("HTTP %d for %s\n", code, url.c_str());
  }
  http.end();
  return ok;
}

int request(const char* method, const String& url, const String& body) {
  if (WiFi.status() != WL_CONNECTED) return -100;
  WiFiClient plain; WiFiClientSecure secure; HTTPClient http;
  if (!beginHttp(http, plain, secure, url)) return -101;
  if (body.length()) http.addHeader("Content-Type", body.startsWith("{") ? "application/json" : "text/plain");
  int code = http.sendRequest(method, body);
  http.end();
  return code;
}

JsonVariantConst path(JsonVariantConst v, const char* p) {
  String key;
  auto flushKey = [&]() { if (key.length()) { v = v[key]; key = ""; } };
  for (const char* c = p; *c; c++) {
    if (*c == '.') { flushKey(); }
    else if (*c == '[') {
      flushKey();
      int idx = atoi(c + 1);
      v = v[idx];
      while (*c && *c != ']') c++;
      if (!*c) break;
    } else key += *c;
  }
  flushKey();
  return v;
}

} // namespace net

#include <ESPmDNS.h>
#include "settings.h"

namespace net {

String bridgeUrl(const char* path) {
  static String cachedFor, cachedHostPort;
  static unsigned long resolvedAt = 0;
  String hp = S.bridge;
  hp.trim();
  if (hp.isEmpty()) return "";
  if (hp.startsWith("http://")) hp = hp.substring(7);
  if (hp.endsWith("/")) hp.remove(hp.length() - 1);
  String host = hp, port = "8765";
  int colon = hp.indexOf(':');
  if (colon > 0) { host = hp.substring(0, colon); port = hp.substring(colon + 1); }

  if (host.endsWith(".local")) {
    // HTTPClient can't resolve .local names itself: ask mDNS, cache for 10 min
    if (cachedFor != hp || millis() - resolvedAt > 600000UL || cachedHostPort.isEmpty()) {
      IPAddress ip = MDNS.queryHost(host.substring(0, host.length() - 6), 2000);
      if (ip == IPAddress(0, 0, 0, 0)) { Serial.printf("mDNS: can't find %s\n", host.c_str()); return ""; }
      cachedFor = hp; resolvedAt = millis();
      cachedHostPort = ip.toString() + ":" + port;
    }
    return "http://" + cachedHostPort + path;
  }
  return "http://" + host + ":" + port + path;
}

} // namespace net

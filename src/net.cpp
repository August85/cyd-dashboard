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


#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace net {
  // GET a URL (http or https) and parse JSON into doc. Returns true on success.
  bool getJson(const String& url, JsonDocument& doc, const char* filterJson = nullptr);
  // Fire a request, returns HTTP status (or negative error code).
  int request(const char* method, const String& url, const String& body = "");
  // Look up "a.b[0].c" in a JSON document.
  JsonVariantConst path(JsonVariantConst root, const char* path);
}

namespace net {
  // Full URL to the Mac helper, resolving "name.local" via mDNS. Empty if not resolvable.
  String bridgeUrl(const char* path);
}

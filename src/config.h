#pragma once
// =====================================================================
//  EDIT THIS FILE to personalise your dashboard.
//  Most of these are only DEFAULTS: once running, change them from the
//  web settings page at http://cyd.local (or the IP shown on the Settings tile).
//  Wi-Fi is NOT set here: on first boot the board opens a hotspot
//  called "CYD-Setup" - connect with your phone and pick your network.
// =====================================================================

// ---- Time zone (POSIX string). Examples:
//  India            "IST-5:30"
//  UK               "GMT0BST,M3.5.0/1,M10.5.0"
//  Central Europe   "CET-1CEST,M3.5.0,M10.5.0/3"
//  US Eastern       "EST5EDT,M3.2.0,M11.1.0"
//  US Pacific       "PST8PDT,M3.2.0,M11.1.0"
#define TIMEZONE      "PST8PDT,M3.2.0,M11.1.0"
#define CLOCK_24H     false

// ---- Weather (Open-Meteo, free, no API key). Find lat/lon on Google Maps.
#define WEATHER_CITY  "San Francisco"
#define WEATHER_LAT   37.77
#define WEATHER_LON   -122.42
#define WEATHER_UNITS_F true               // true = Fahrenheit
#define WEATHER_REFRESH_MIN 15

// ---- Automation: auto-dim backlight with the light sensor (LDR on GPIO34)
#define AUTO_DIM        true
#define BRIGHT_MAX      255
#define BRIGHT_MIN      15
// Raw LDR values (see "Actions" page footer for the live reading).
// On most CYDs: bright room ~0-50, dark room ~300+.
#define LDR_BRIGHT_RAW  20
#define LDR_DARK_RAW    400

// ---- Automation: switch the screen off at night (0-23h). Tap to wake.
#define NIGHT_OFF       true
#define NIGHT_START_H   23
#define NIGHT_END_H     7

// ---- Heart rate over Bluetooth: leave "" to use the first heart-rate broadcaster found,
//      or part of its name, e.g. "WHOOP". (Changeable at http://cyd.local)
#define HR_DEVICE_NAME  "WHOOP"
// Your band's fixed Bluetooth address (lets the display connect straight to it). "" = find by name.
#define HR_DEVICE_ADDR  "e5:e5:fe:5a:29:58"

// ---- Glucose range (mg/dL) for colours
#define GLUCOSE_LOW     70
#define GLUCOSE_HIGH    180

// ---- Desk timer defaults (minutes)
#define TIMER_FOCUS_MIN 25
#define TIMER_BREAK_MIN 5

#define FW_VERSION      "3.2.0"
#define HOSTNAME        "cyd"           // -> http://cyd.local

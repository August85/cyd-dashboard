# CYD Info Dashboard (ESP32-2432S028R)

A swipeable info screen for the 2.8" "Cheap Yellow Display".

A **home screen of tiles**: tap a tile to open it, tap **< Home** (top-left) to come back.

| Tile | What it shows |
|---|---|
| **Health** | Live glucose (FreeStyle Libre via LibreLinkUp) with trend arrow and 12-hour graph, plus live heart rate and HRV over Bluetooth from your WHOOP. Beeps and lights the LED when glucose is out of range |
| **Timer** | Desk focus timer: Focus / Break countdowns and a stopwatch in big digits. Start, pause, reset, +/-5 min. Beeps when done, then sets up your break. Counts today's sessions |
| **Clock** | Big time, weekday, date |
| **Weather** | Current conditions + 3-day forecast (Open-Meteo, no API key) |
| **AI Pulse** | Nerdy LLM-world data: Claude / OpenAI / GitHub / Cloudflare status lights, trending Hugging Face models, today's most-upvoted AI papers, Hacker News AI stories of the day, hottest new LLM repos on GitHub this week. Tap a tab to switch, tap the list to refresh |
| **Settings** | The display's address, glucose and heart-rate connection status, sound on/off, restart, reset Wi-Fi |

**Web settings:** open **http://cyd.local** (or the IP on the Settings tile) on any phone or computer on the same Wi-Fi to change city, time zone, timer lengths, glucose range, brightness and night hours. No re-flashing needed.

**Automations:** auto-dim with the light sensor, screen off at night (tap to wake), glucose low/high alerts, timer beeps.

Everything runs on the display itself: no app or server on your computer.

---

## Option A: quick try, no install (prebuilt firmware)

`cyd-dashboard-merged.bin` is built with the default `config.h`. Settings are changed at http://cyd.local.

> Upgrading from v1? Flash v2 **once over USB** with the merged file (it changes the flash layout to allow Wi-Fi updates). After that, use [updates over Wi-Fi](#updates-over-wi-fi). Flashing the merged file erases the saved Wi-Fi, so you'll join **CYD-Setup** once more.

1. Open **https://espressif.github.io/esptool-js/** in Chrome or Edge.
2. Plug in the CYD with a **data** USB cable, click **Connect**, choose the serial port.
   (If no port appears, install the CH340 driver: search "CH340 driver" for your OS.)
3. Flash address `0x0`, choose `cyd-dashboard-merged.bin`, click **Program**.
4. Press the **RST** button on the board.

## Option B: build it yourself (to customise)

1. Install **VS Code** and the **PlatformIO IDE** extension.
2. *File > Open Folder* and pick this `cyd-dashboard` folder. PlatformIO downloads everything it needs.
3. Edit **`src/config.h`** for the default settings.
4. Click the **→ Upload** arrow in the blue status bar. Open the **plug icon** (Serial Monitor) to see logs.

Arduino IDE instead? Install the ESP32 board package (2.0.x), libraries *TFT_eSPI*, *XPT2046_Touchscreen*, *ArduinoJson*, *WiFiManager* (tzapu), *NimBLE-Arduino* 1.4.x, copy `arduino-ide/User_Setup.h` over `Arduino/libraries/TFT_eSPI/User_Setup.h`, put the `src` folder inside a sketch folder named `cyd_dashboard` with an empty `cyd_dashboard.ino`, choose board "ESP32 Dev Module" and partition "Minimal SPIFFS (1.9MB APP with OTA)".

## Updates over Wi-Fi

See **[UPDATING.md](UPDATING.md)** for step-by-step instructions. In short: download [`firmware-ota.bin`](https://github.com/August85/cyd-dashboard/blob/main/firmware-ota.bin) from the repo and upload it at http://cyd.local/update. Wi-Fi, settings and timer totals are kept.

## Health setup

**Glucose (LibreLinkUp):** the display logs in to LibreLinkUp itself, like the LibreLinkUp phone app.
1. In the Libre app: Connected Apps > LibreLinkUp > invite a second email (a follower account).
2. Install LibreLinkUp on a phone once, sign in with that email, accept the invite and the terms.
3. On http://cyd.local enter that email and password under **Glucose** and Save. The reading appears within a minute.

The password is stored on the display and never shown on the settings page. LibreLinkUp's API is unofficial, so Abbott may change it. Not a medical device.

**Heart rate (Bluetooth):** in the WHOOP app go to Device settings and turn on **Broadcast Heart Rate**. If nothing finds it, **reboot the band from the WHOOP app** (toggling broadcast alone may not help), and re-check the toggle after WHOOP firmware updates. Your phone can stay connected at the same time. The display also connects straight to the band's fixed Bluetooth address (set in `HR_DEVICE_ADDR` / on the settings page). The display finds it within about 20 s and shows heart rate, HRV (RMSSD from beat-to-beat intervals, last ~2 minutes) and a 10-minute graph. Recovery, sleep and strain are calculated in WHOOP's cloud and aren't sent over Bluetooth, so they aren't shown. Any standard Bluetooth heart-rate sensor works; set the name filter on the settings page (blank = first one found).

## First boot: Wi-Fi

The screen shows **"Wi-Fi setup"**. On your phone, join the Wi-Fi **CYD-Setup**, a page opens (or go to `http://192.168.4.1`), pick your network and enter the password. It's remembered after that.
To change networks later: **hold your finger on the screen while pressing RST**.

## Troubleshooting

| Problem | Fix |
|---|---|
| White/blank screen or wrong colours | In `platformio.ini` change `-DILI9341_2_DRIVER=1` to `-DILI9341_DRIVER=1`. Boards with **two USB ports** use an ST7789: use `-DST7789_DRIVER=1` and add `-DTFT_INVERSION_OFF`/`ON` as needed |
| Taps land in the wrong place | Adjust `TS_MINX/MAXX/MINY/MAXY` in `src/hw.cpp` (watch Serial for raw values) |
| Screen too dim / bright | The web settings page shows the live light-sensor value: note it in a bright and a dark room and enter both |
| Heart rate stays on "Searching..." | Check Broadcast Heart Rate is on in the WHOOP app. The Health screen lists Bluetooth devices it can see under "Nearby": if your band shows there with a different name, put part of that name in the heart-rate name field at http://cyd.local (or leave it blank). If the band isn't listed, it may only accept one connection: try with the phone's Bluetooth off |
| Glucose shows a login error | Log in to the LibreLinkUp phone app with the same follower account and accept any new terms |
| cyd.local doesn't open | Use the IP shown on the Settings tile |
| Upload fails "Failed to connect" | Hold **BOOT**, press **RST**, release BOOT, upload again |

## Adding your own page

1. Copy `src/pages/JsonPage.h` to e.g. `src/pages/MyPage.h`, rename the class.
2. `title()`, `color()` and `drawIcon()` make its home tile, `tileInfo()` adds live text to the tile. `update()` fetches data on a timer and returns `true` when the screen should redraw; `draw()` paints the area below the header (y ≥ 30); `onTap()` handles taps.
3. In `src/main.cpp`: `#include "pages/MyPage.h"`, add `static MyPage myPage;` and put `&myPage` into `PAGES[]` (6 tiles fit on the home screen in a 3x2 grid; change `COLS` in HomePage.h for more).

Fetch JSON with `net::getJson(url, doc)`.

## Pin reference (CYD)

Display (HSPI): MOSI 13, MISO 12, SCK 14, CS 15, DC 2, backlight 21 · Touch (separate SPI): CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36 · RGB LED: R 4, G 16, B 17 (active low) · Light sensor: 34 · Speaker: 26 · SD card: CS 5 (VSPI 18/19/23)

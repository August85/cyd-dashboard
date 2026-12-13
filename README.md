# CYD Info Dashboard (ESP32-2432S028R)

A swipeable info screen for the 2.8" "Cheap Yellow Display".

| Page | What it shows |
|---|---|
| **Clock** | Big time, weekday, date, seconds bar (NTP-synced) |
| **Weather** | Current temp, feels-like, humidity, wind + 3-day forecast (Open-Meteo, no API key) |
| **Data** | Any values from any JSON URL (crypto, exchange rates, your own API...). Tap to refresh |
| **Actions** | Up to 4 buttons that call a webhook (Home Assistant, ntfy.sh, IFTTT, Node-RED...) |

**Automations built in**
- Auto-dims the backlight using the onboard light sensor
- Turns the screen off at night (tap to wake for 30 s)
- Optional auto-rotate through pages
- RGB LED flashes blue while an action runs, then green (OK) or red (failed)

**Controls:** swipe left/right, or tap the left/right half of the top bar, to change page.

---

## Option A: quick try, no install (prebuilt firmware)

`cyd-dashboard-merged.bin` is built with the default `config.h` (India time, New Delhi weather, sample buttons).

1. Open **https://espressif.github.io/esptool-js/** in Chrome or Edge.
2. Plug in the CYD with a **data** USB cable, click **Connect**, choose the serial port.
   (If no port appears, install the CH340 driver: search "CH340 driver" for your OS.)
3. Flash address `0x0`, choose `cyd-dashboard-merged.bin`, click **Program**.
4. Press the **RST** button on the board.

## Option B: build it yourself (to customise)

1. Install **VS Code** and the **PlatformIO IDE** extension.
2. *File > Open Folder* and pick this `cyd-dashboard` folder. PlatformIO downloads everything it needs.
3. Edit **`src/config.h`** (time zone, weather location, data URLs, buttons, dim levels).
4. Click the **→ Upload** arrow in the blue status bar. Open the **plug icon** (Serial Monitor) to see logs.

Arduino IDE instead? Install the ESP32 board package (2.0.x), libraries *TFT_eSPI*, *XPT2046_Touchscreen*, *ArduinoJson*, *WiFiManager* (tzapu), copy `arduino-ide/User_Setup.h` over `Arduino/libraries/TFT_eSPI/User_Setup.h`, put the `src` folder inside a sketch folder named `cyd_dashboard` with an empty `cyd_dashboard.ino`, choose board "ESP32 Dev Module" and partition "Huge APP".

## First boot: Wi-Fi

The screen shows **"Wi-Fi setup"**. On your phone, join the Wi-Fi **CYD-Setup**, a page opens (or go to `http://192.168.4.1`), pick your network and enter the password. It's remembered after that.
To change networks later: **hold your finger on the screen while pressing RST**.

## Troubleshooting

| Problem | Fix |
|---|---|
| White/blank screen or wrong colours | In `platformio.ini` change `-DILI9341_2_DRIVER=1` to `-DILI9341_DRIVER=1`. Boards with **two USB ports** use an ST7789: use `-DST7789_DRIVER=1` and add `-DTFT_INVERSION_OFF`/`ON` as needed |
| Taps land in the wrong place | Adjust `TS_MINX/MAXX/MINY/MAXY` in `src/hw.cpp` (watch Serial for raw values) |
| Screen too dim / bright | Look at "Light sensor" on the Actions page in a bright and a dark room, put those numbers in `LDR_BRIGHT_RAW` / `LDR_DARK_RAW` |
| Upload fails "Failed to connect" | Hold **BOOT**, press **RST**, release BOOT, upload again |

## Adding your own page

1. Copy `src/pages/JsonPage.h` to e.g. `src/pages/MyPage.h`, rename the class.
2. `update()` fetches data on a timer and returns `true` when the screen should redraw; `draw()` paints the area below the header (y ≥ 30); `onTap()` handles taps.
3. In `src/main.cpp`: `#include "pages/MyPage.h"`, add `static MyPage myPage;` and put `&myPage` into `PAGES[]`.

Fetch JSON with `net::getJson(url, doc)` and call webhooks with `net::request("POST", url, body)`.

## Pin reference (CYD)

Display (HSPI): MOSI 13, MISO 12, SCK 14, CS 15, DC 2, backlight 21 · Touch (separate SPI): CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36 · RGB LED: R 4, G 16, B 17 (active low) · Light sensor: 34 · Speaker: 26 · SD card: CS 5 (VSPI 18/19/23)

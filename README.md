# CYD Info Dashboard (ESP32-2432S028R)

A swipeable info screen for the 2.8" "Cheap Yellow Display".

A **home screen of tiles**: tap a tile to open it, tap **< Home** (top-left) to come back.

| Tile | What it shows |
|---|---|
| **Health** | Live glucose (FreeStyle Libre) with trend arrow and 3-hour graph, plus Whoop recovery, HRV, resting HR, sleep, strain, SpO2, calories. Beeps and lights the LED when glucose is out of range |
| **Timer** | Desk focus timer: Focus / Break countdowns and a stopwatch in big digits. Start, pause, reset, +/-5 min. Beeps when done, then sets up your break. Counts today's sessions |
| **Mac** | CPU, RAM, disk, network speed, top apps of your Mac |
| **Clock** | Big time, weekday, date |
| **Weather** | Current conditions + 3-day forecast (Open-Meteo, no API key) |
| **Data** | Any values from any JSON URL (crypto, exchange rates...). Tap to refresh |
| **Actions** | Buttons that call a webhook (Home Assistant, ntfy.sh, IFTTT...) |
| **Settings** | The display's address, Mac helper status, sound on/off, restart, reset Wi-Fi |

**Web settings:** open **http://cyd.local** (or the IP on the Settings tile) on any phone or computer on the same Wi-Fi to change city, time zone, timer lengths, glucose range, brightness and night hours. No re-flashing needed.

**Automations:** auto-dim with the light sensor, screen off at night (tap to wake), glucose low/high alerts, timer beeps.

Health and Mac data come from a small helper on your Mac, see [Mac helper](#mac-helper-health--mac-stats).

---

## Option A: quick try, no install (prebuilt firmware)

`cyd-dashboard-merged.bin` is built with the default `config.h`. Everything except the Data/Actions lists can then be changed at http://cyd.local.

> Upgrading from v1? Flash v2 **once over USB** with the merged file (it changes the flash layout to allow Wi-Fi updates). After that, use [updates over Wi-Fi](#updates-over-wi-fi). Flashing the merged file erases the saved Wi-Fi, so you'll join **CYD-Setup** once more.

1. Open **https://espressif.github.io/esptool-js/** in Chrome or Edge.
2. Plug in the CYD with a **data** USB cable, click **Connect**, choose the serial port.
   (If no port appears, install the CH340 driver: search "CH340 driver" for your OS.)
3. Flash address `0x0`, choose `cyd-dashboard-merged.bin`, click **Program**.
4. Press the **RST** button on the board.

## Option B: build it yourself (to customise)

1. Install **VS Code** and the **PlatformIO IDE** extension.
2. *File > Open Folder* and pick this `cyd-dashboard` folder. PlatformIO downloads everything it needs.
3. Edit **`src/config.h`** for the Data and Actions lists and the default settings.
4. Click the **→ Upload** arrow in the blue status bar. Open the **plug icon** (Serial Monitor) to see logs.

Arduino IDE instead? Install the ESP32 board package (2.0.x), libraries *TFT_eSPI*, *XPT2046_Touchscreen*, *ArduinoJson*, *WiFiManager* (tzapu), copy `arduino-ide/User_Setup.h` over `Arduino/libraries/TFT_eSPI/User_Setup.h`, put the `src` folder inside a sketch folder named `cyd_dashboard` with an empty `cyd_dashboard.ino`, choose board "ESP32 Dev Module" and partition "Minimal SPIFFS (1.9MB APP with OTA)".

## Updates over Wi-Fi

- **From the browser:** open http://cyd.local/update and upload `firmware-ota.bin` (prebuilt) or your own `.pio/build/cyd/firmware.bin` after ✓ Build in PlatformIO.
- **From PlatformIO:** choose the `env:cyd-ota` environment in the status bar and press Upload (or `pio run -e cyd-ota -t upload`).

## Mac helper (Health + Mac stats)

`mac-bridge/desk_bridge.py` is a small Python server (standard library only) that runs on your Mac and serves `/api/mac` and `/api/health` to the display.

1. `cd mac-bridge && ./install.sh` starts it now and at every login, and opens its status page (http://localhost:8765).
   The first run creates `~/.desk-bridge/config.json`. macOS may ask to allow incoming connections for Python: click Allow.
2. **Glucose:** if the **Ma Sugar** app is running, nothing else is needed (it reads `~/Documents/Ma Sugar/readings.csv`; macOS may ask to let Python access Documents). Otherwise put your LibreLinkUp follower login in `libre_email` / `libre_password` in the config.
3. **Whoop:** go to https://developer.whoop.com, sign in with your Whoop account, create an app (any name), add the redirect URL `http://localhost:8765/whoop/callback`, tick the read scopes (recovery, cycles, sleep, profile, body measurement). Copy the Client ID and Secret into `whoop_client_id` / `whoop_client_secret`, run `./install.sh` again, then click **Sign in to Whoop** on http://localhost:8765.
4. On the display's web settings, set **Mac helper** to the address the status page shows (e.g. `Your-Mac.local:8765`).

Logs: `~/.desk-bridge/bridge.log`. Stop it: `./uninstall.sh`. The helper answers anyone on your home network; don't run it on public Wi-Fi.

## First boot: Wi-Fi

The screen shows **"Wi-Fi setup"**. On your phone, join the Wi-Fi **CYD-Setup**, a page opens (or go to `http://192.168.4.1`), pick your network and enter the password. It's remembered after that.
To change networks later: **hold your finger on the screen while pressing RST**.

## Troubleshooting

| Problem | Fix |
|---|---|
| White/blank screen or wrong colours | In `platformio.ini` change `-DILI9341_2_DRIVER=1` to `-DILI9341_DRIVER=1`. Boards with **two USB ports** use an ST7789: use `-DST7789_DRIVER=1` and add `-DTFT_INVERSION_OFF`/`ON` as needed |
| Taps land in the wrong place | Adjust `TS_MINX/MAXX/MINY/MAXY` in `src/hw.cpp` (watch Serial for raw values) |
| Screen too dim / bright | The web settings page shows the live light-sensor value: note it in a bright and a dark room and enter both |
| Health / Mac tiles say "Can't find the Mac helper" | Check http://localhost:8765 on the Mac, then enter the IP:port it shows (instead of the .local name) in web settings |
| cyd.local doesn't open | Use the IP shown on the Settings tile |
| Upload fails "Failed to connect" | Hold **BOOT**, press **RST**, release BOOT, upload again |

## Adding your own page

1. Copy `src/pages/JsonPage.h` to e.g. `src/pages/MyPage.h`, rename the class.
2. `title()`, `color()` and `drawIcon()` make its home tile, `tileInfo()` adds live text to the tile. `update()` fetches data on a timer and returns `true` when the screen should redraw; `draw()` paints the area below the header (y ≥ 30); `onTap()` handles taps.
3. In `src/main.cpp`: `#include "pages/MyPage.h"`, add `static MyPage myPage;` and put `&myPage` into `PAGES[]` (8 tiles fit on the home screen).

Fetch JSON with `net::getJson(url, doc)` and call webhooks with `net::request("POST", url, body)`.

## Pin reference (CYD)

Display (HSPI): MOSI 13, MISO 12, SCK 14, CS 15, DC 2, backlight 21 · Touch (separate SPI): CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36 · RGB LED: R 4, G 16, B 17 (active low) · Light sensor: 34 · Speaker: 26 · SD card: CS 5 (VSPI 18/19/23)

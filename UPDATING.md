# Updating the display (keeps all your data)

Updates go over Wi-Fi. They only replace the program, so everything you saved stays:
Wi-Fi login, web settings (city, time zone, LibreLinkUp login, timer lengths, brightness...) and today's timer totals.

## Normal update, from any browser (about 1 minute)

1. Download the new **`firmware-ota.bin`**:
   - GitHub: open https://github.com/August85/cyd-dashboard/blob/main/firmware-ota.bin and click the **Download raw file** button (top right of the file view), or
   - your Mac: it's in `~/code/cyd-dashboard/firmware-ota.bin` after Claude copies a new version there.
2. Make sure your computer or phone is on the **same Wi-Fi** as the display.
3. Open **http://cyd.local/update** (if that doesn't open, use the IP shown on the display's Settings tile, e.g. `http://192.168.1.42/update`).
4. Click **Choose File**, pick `firmware-ota.bin`, click **Upload and install**.
5. The display shows "Updating firmware..." with a progress bar, then "Updated! Restarting...". Wait ~30 seconds.
6. Check the version: it's on the boot screen and on the Settings tile.

Don't unplug the display during step 5. If anything goes wrong mid-update, the display simply keeps running the previous version.

## Update from your own build (PlatformIO)

1. Open the `cyd-dashboard` folder in VS Code with PlatformIO.
2. In the bottom status bar, switch the environment to **env:cyd-ota**.
3. Click **→ Upload**. PlatformIO builds and sends it to `cyd.local` over Wi-Fi.
   (Or in a terminal: `pio run -e cyd-ota -t upload`.)

## Only if the display won't start (USB recovery)

Flashing over USB with `cyd-dashboard-merged.bin` at address `0x0` **erases everything** (Wi-Fi and settings). Use it only to recover a board that doesn't boot. To keep your data over USB instead, flash `firmware-ota.bin` at address **0x10000** with https://espressif.github.io/esptool-js/.

## For developers: rules that keep data safe

- Don't change `board_build.partitions` (min_spiffs) or the NVS namespaces (`cyd`, `timer`): settings live there.
- New settings must have defaults in `settings::load()`, so older saved data keeps working.

// CYD (ESP32-2432S028R) config for TFT_eSPI.
// Arduino IDE only: copy this file over Arduino/libraries/TFT_eSPI/User_Setup.h

#define ILI9341_2_DRIVER 1
#define TFT_WIDTH 240
#define TFT_HEIGHT 320
#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS 15
#define TFT_DC 2
#define TFT_RST -1
#define TFT_BL 21
#define TFT_BACKLIGHT_ON HIGH
#define USE_HSPI_PORT 1
#define SPI_FREQUENCY 55000000
#define SPI_READ_FREQUENCY 20000000
#define LOAD_GLCD 1
#define LOAD_FONT2 1
#define LOAD_FONT4 1
#define LOAD_FONT6 1
#define LOAD_FONT7 1
#define LOAD_FONT8 1
#define LOAD_GFXFF 1
#define SMOOTH_FONT 1

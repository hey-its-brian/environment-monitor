// User_Setup.h — TFT_eSPI pin configuration for ESP32 DevKit-1 + ILI9341 red PCB
// Place this file in the same folder as environment-monitor.ino.
// The Arduino IDE adds the sketch folder to the include path, so TFT_eSPI
// will find this file in preference to its own library copy.

#define USER_SETUP_LOADED 1   // Prevents the library from loading its own setup
#define USER_SETUP_ID 100

// ── Display driver ─────────────────────────────────────────────────────────
#define ILI9341_DRIVER

// ── Display resolution ─────────────────────────────────────────────────────
#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// ── SPI pins (ESP32 DevKit-1) ──────────────────────────────────────────────
#define TFT_MOSI 23   // SDI / MOSI
#define TFT_SCLK 18   // SCK
#define TFT_CS   33   // Chip Select  (GPIO33 — safe, not a strapping pin)
#define TFT_DC   26   // Data/Command (GPIO26 — safe, not a strapping pin)
#define TFT_RST   4   // Reset

// SDO (MISO) is not connected — this display module doesn't expose it

// ── Fonts to include in the build ─────────────────────────────────────────
#define LOAD_GLCD    // Font 1:  8 px Adafruit GLCD
#define LOAD_FONT2   // Font 2: 16 px
#define LOAD_FONT4   // Font 4: 26 px
#define LOAD_FONT6   // Font 6: 48 px (digits, '.', '-', ':' only)
#define LOAD_FONT7   // Font 7: 48 px 7-segment style (digits only)
#define SMOOTH_FONT  // Enable VLW smooth-font support (unused here but harmless)

// ── SPI clock speeds ───────────────────────────────────────────────────────
#define SPI_FREQUENCY       40000000   // 40 MHz write
#define SPI_READ_FREQUENCY  20000000   // 20 MHz read (unused without MISO)

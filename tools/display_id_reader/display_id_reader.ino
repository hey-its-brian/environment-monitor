/**
 * Display Chip ID Reader
 *
 * Reads SPI ID registers from the TFT display to identify the driver chip.
 *
 * WIRING (temporary — add MISO for this test only):
 *   TFT CS    → D33 (GPIO33)
 *   TFT DC    → D26 (GPIO26)
 *   TFT RST   → D4  (GPIO4)
 *   TFT MOSI  → D23 (GPIO23)
 *   TFT SCK   → D18 (GPIO18)
 *   TFT SDO   → D19 (GPIO19)  ← ADD THIS WIRE for ID reading
 *   TFT LED   → D32 (GPIO32)  ← 3.3V or leave connected
 *   TFT VCC   → 3V3
 *   TFT GND   → GND
 *
 * After the test, disconnect SDO from D19 (MISO is not needed for normal display use).
 *
 * KNOWN CHIP IDs (read from register 0xD3 or 0x04):
 *   ILI9341  → 0x9341
 *   ILI9342  → 0x9342
 *   ST7789   → 0x8552
 *   ST7789V  → 0x8552
 *   HX8357D  → 0x9957
 *   ST7735   → 0x7735
 *   ILI9481  → 0x9481
 *   ILI9486  → 0x9486
 *   ILI9488  → 0x9488
 */

#include <SPI.h>

// Pin definitions — must match your ESPHome config
#define TFT_CS   33
#define TFT_DC   26
#define TFT_RST  4
#define TFT_MOSI 23
#define TFT_SCK  18
#define TFT_MISO 19
#define TFT_LED  32

// SPI clock for ID reading — keep slow for reliability
#define SPI_FREQ 1000000

void tft_select()   { digitalWrite(TFT_CS, LOW); }
void tft_deselect() { digitalWrite(TFT_CS, HIGH); }
void tft_command()  { digitalWrite(TFT_DC, LOW); }
void tft_data()     { digitalWrite(TFT_DC, HIGH); }

void sendCommand(uint8_t cmd) {
  tft_command();
  SPI.transfer(cmd);
}

uint8_t readByte() {
  return SPI.transfer(0x00);
}

/**
 * Read N bytes from a display register.
 * Many display controllers send a dummy byte before the actual data.
 */
void readRegister(uint8_t reg, uint8_t *buf, uint8_t len, bool skipDummy) {
  tft_select();
  sendCommand(reg);
  tft_data();
  if (skipDummy) readByte(); // discard dummy byte
  for (uint8_t i = 0; i < len; i++) {
    buf[i] = readByte();
  }
  tft_deselect();
}

void resetDisplay() {
  digitalWrite(TFT_RST, HIGH);
  delay(50);
  digitalWrite(TFT_RST, LOW);
  delay(150);
  digitalWrite(TFT_RST, HIGH);
  delay(150);
}

void printHex(uint8_t *buf, uint8_t len) {
  for (uint8_t i = 0; i < len; i++) {
    if (buf[i] < 0x10) Serial.print("0");
    Serial.print(buf[i], HEX);
    Serial.print(" ");
  }
}

void identifyChip(uint8_t *d3, uint8_t *x04) {
  uint16_t id_d3 = ((uint16_t)d3[1] << 8) | d3[2];
  uint16_t id_04 = ((uint16_t)x04[1] << 8) | x04[2];

  Serial.println();
  Serial.println("=== IDENTIFICATION ===");

  // Try 0xD3 first (most reliable for ILI/ST chips)
  Serial.print("0xD3 chip ID: 0x");
  if (d3[1] < 0x10) Serial.print("0");
  Serial.print(d3[1], HEX);
  if (d3[2] < 0x10) Serial.print("0");
  Serial.println(d3[2], HEX);

  switch (id_d3) {
    case 0x9341: Serial.println("  → ILI9341 (use model: ILI9341 in ESPHome)"); break;
    case 0x9342: Serial.println("  → ILI9342 (use model: ILI9342 in ESPHome)"); break;
    case 0x8552: Serial.println("  → ST7789 / ST7789V (use model: ST7789V in ESPHome)"); break;
    case 0x9957: Serial.println("  → HX8357D (use model: HX8357D in ESPHome)"); break;
    case 0x7735: Serial.println("  → ST7735 (use model: ST7735 in ESPHome)"); break;
    case 0x9481: Serial.println("  → ILI9481 (use model: ILI9481 in ESPHome)"); break;
    case 0x9486: Serial.println("  → ILI9486 (use model: ILI9486 in ESPHome)"); break;
    case 0x9488: Serial.println("  → ILI9488 (use model: ILI9488 in ESPHome)"); break;
    case 0x0000: Serial.println("  → 0x0000: MISO not connected, or chip not responding"); break;
    case 0xFFFF: Serial.println("  → 0xFFFF: Bus held HIGH — check wiring"); break;
    default:
      Serial.print("  → Unknown ID. Try 0x04 result: 0x");
      if (x04[1] < 0x10) Serial.print("0");
      Serial.print(x04[1], HEX);
      if (x04[2] < 0x10) Serial.print("0");
      Serial.println(x04[2], HEX);
      break;
  }

  // Cross-check with 0x04
  if (id_d3 == 0x0000 || id_d3 == 0xFFFF) {
    Serial.print("0x04 chip ID (fallback): 0x");
    if (x04[1] < 0x10) Serial.print("0");
    Serial.print(x04[1], HEX);
    if (x04[2] < 0x10) Serial.print("0");
    Serial.println(x04[2], HEX);
    switch (id_04) {
      case 0x9341: Serial.println("  → ILI9341"); break;
      case 0x9342: Serial.println("  → ILI9342"); break;
      case 0x8552: Serial.println("  → ST7789 / ST7789V"); break;
      case 0x0000: Serial.println("  → Still 0x0000 — SDO wire not connected to D19?"); break;
      case 0xFFFF: Serial.println("  → Still 0xFFFF — bus issue"); break;
      default:
        Serial.print("  → Unknown: 0x");
        Serial.println(id_04, HEX);
        break;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println();
  Serial.println("=== TFT Display Chip ID Reader ===");
  Serial.println("Pins: CS=33  DC=26  RST=4  MOSI=23  SCK=18  MISO=19");
  Serial.println();

  // Pin setup
  pinMode(TFT_CS,  OUTPUT); digitalWrite(TFT_CS,  HIGH);
  pinMode(TFT_DC,  OUTPUT); digitalWrite(TFT_DC,  HIGH);
  pinMode(TFT_RST, OUTPUT); digitalWrite(TFT_RST, HIGH);
  pinMode(TFT_LED, OUTPUT); digitalWrite(TFT_LED, HIGH); // backlight on

  // SPI init
  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, TFT_CS);
  SPI.setFrequency(SPI_FREQ);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);

  // Hardware reset
  resetDisplay();

  // -- Read register 0x04 (Display ID Info, 3 bytes after dummy) --
  uint8_t reg04[4] = {0};
  readRegister(0x04, reg04, 4, false); // byte 0 = dummy
  Serial.print("Reg 0x04 raw (4 bytes): ");
  printHex(reg04, 4);
  Serial.println();

  // -- Read register 0xD3 (IC Device Code, 3 bytes after dummy) --
  uint8_t regD3[4] = {0};
  readRegister(0xD3, regD3, 4, false);
  Serial.print("Reg 0xD3 raw (4 bytes): ");
  printHex(regD3, 4);
  Serial.println();

  // -- Read register 0xDA (ID1) --
  uint8_t regDA[2] = {0};
  readRegister(0xDA, regDA, 2, true); // skip dummy
  Serial.print("Reg 0xDA (ID1):         ");
  printHex(regDA, 2);
  Serial.println();

  // -- Read register 0xDB (ID2) --
  uint8_t regDB[2] = {0};
  readRegister(0xDB, regDB, 2, true);
  Serial.print("Reg 0xDB (ID2):         ");
  printHex(regDB, 2);
  Serial.println();

  // -- Read register 0xDC (ID3) --
  uint8_t regDC[2] = {0};
  readRegister(0xDC, regDC, 2, true);
  Serial.print("Reg 0xDC (ID3):         ");
  printHex(regDC, 2);
  Serial.println();

  // Identify based on results
  identifyChip(regD3, reg04);

  Serial.println();
  Serial.println("Done. Paste all output above if you need help identifying the chip.");
}

void loop() {
  // Nothing — results are in setup()
}

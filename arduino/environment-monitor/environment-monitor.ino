/**
 * Environment Monitor
 * ESP32 DevKit-1 + 3.2" ILI9341 TFT + BMP180 + DHT11 + BH1750
 *
 * Displays temperature (°F), humidity (%), and pressure (hPa) on a dark-themed
 * screen with drawn icons and a pressure bar graph. Publishes all four sensor
 * readings to Home Assistant via MQTT discovery. Supports OTA updates.
 *
 * Required libraries (install via Arduino IDE → Library Manager):
 *   TFT_eSPI              by Bodmer
 *   Adafruit BMP085       by Adafruit
 *   DHT sensor library    by Adafruit
 *   Adafruit Unified Sensor  by Adafruit  (dependency of the two above)
 *   BH1750                by Christopher Laws
 *   PubSubClient          by Nick O'Leary
 *
 * Pin wiring summary:
 *   TFT CS   → GPIO33    TFT DC   → GPIO26    TFT RST  → GPIO4
 *   TFT MOSI → GPIO23    TFT SCK  → GPIO18    TFT LED  → GPIO32
 *   BMP180 / BH1750 SDA → GPIO21  SCL → GPIO22
 *   DHT11 DATA          → GPIO27
 */

#include <TFT_eSPI.h>        // Reads User_Setup.h from this folder for pin config
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_BMP085.h>
#include <DHT.h>
#include <BH1750.h>

#include "config.h"

// ── Hardware pins ─────────────────────────────────────────────────────────
#define TFT_LED  32   // Backlight — HIGH = on
#define DHT_PIN  27
#define DHT_TYPE DHT11

// ── Color palette (RGB565) ────────────────────────────────────────────────
// Formula: ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
#define C_BG          0x0841   //  #080808  near-black background
#define C_HEADER_BG   0x0088   //  #001040  dark navy header
#define C_HEADER_FG   0x07FF   //  #00FFFF  cyan  (= TFT_CYAN)
#define C_ACCENT      0xFB20   //  #FF6600  orange accent line
#define C_LABEL       0x528A   //  #505050  grey labels
#define C_TEMP        0xFB20   //  #FF6600  orange temperature
#define C_HUMID       0x067F   //  #00CCFF  light blue humidity
#define C_PRESS       0x0660   //  #00CC00  green pressure (normal)
#define C_PRESS_WARN  0xFB20   //  #FF6600  orange pressure (out of range)
#define C_DIVIDER     0x18C3   //  #1A1A1A  dark section dividers
#define C_BAR_BG      0x1106   //  #102030  bar graph background

// ── Layout — pixel Y coordinates for each section ─────────────────────────
#define Y_HEADER_TOP   0
#define Y_HEADER_BOT  44      // 45 px header

#define Y_TEMP_TOP    45
#define Y_TEMP_BOT   154      // 110 px temperature section

#define Y_DIV1        155     // 2 px divider

#define Y_HUMID_TOP  157
#define Y_HUMID_BOT  248      // 92 px humidity section

#define Y_DIV2        249     // 2 px divider

#define Y_PRESS_TOP  251
#define Y_PRESS_BOT  319      // 69 px pressure section

#define SCREEN_W     240
#define SCREEN_H     320

// ── Pressure bar graph geometry ───────────────────────────────────────────
#define BAR_X       15
#define BAR_Y      298
#define BAR_W      210
#define BAR_H       12
#define PRESS_MIN  970.0f
#define PRESS_MAX 1040.0f
#define PRESS_LO  1005.0f     // "normal" band — green inside, orange outside
#define PRESS_HI  1025.0f

// ── Timing ────────────────────────────────────────────────────────────────
#define SENSOR_INTERVAL   10000UL   // read sensors every 10 s
#define DISPLAY_INTERVAL   5000UL   // refresh display every  5 s
#define MQTT_INTERVAL     30000UL   // publish MQTT every    30 s

// ── Objects ───────────────────────────────────────────────────────────────
TFT_eSPI       tft;
Adafruit_BMP085 bmp;
DHT            dht(DHT_PIN, DHT_TYPE);
BH1750         lightMeter;
WiFiClient     wifiClient;
PubSubClient   mqtt(wifiClient);

// ── Sensor readings ───────────────────────────────────────────────────────
float g_temp_f   = NAN;
float g_humidity = NAN;
float g_pressure = NAN;
float g_lux      = NAN;

// ── Timers ────────────────────────────────────────────────────────────────
unsigned long lastSensor  = 0;
unsigned long lastDisplay = 0;
unsigned long lastMqtt    = 0;

// ── Forward declarations ──────────────────────────────────────────────────
void readSensors();
void drawStaticUI();
void updateValues();
void drawThermometer(int cx, int y_top, uint16_t color);
void drawWaterDrop(int cx, int y_top, uint16_t color);
void connectWifi();
void connectMqtt();
void publishDiscovery();
void publishState();


// ══════════════════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== Environment Monitor ===");

  // Backlight on immediately so the screen lights up before init
  pinMode(TFT_LED, OUTPUT);
  digitalWrite(TFT_LED, HIGH);

  // Display
  tft.init();
  tft.setRotation(0);       // Portrait, USB connector at bottom
  tft.fillScreen(C_BG);

  // Show a splash while sensors and WiFi start
  tft.setTextFont(4);
  tft.setTextColor(C_HEADER_FG, C_BG);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Starting up...", SCREEN_W / 2, SCREEN_H / 2);

  // I2C + sensors
  Wire.begin(21, 22);
  if (!bmp.begin()) {
    Serial.println("WARNING: BMP180 not found — check wiring");
  }
  dht.begin();
  lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE);

  // WiFi
  connectWifi();

  // OTA
  ArduinoOTA.setHostname("env-monitor");
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextFont(4);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("OTA Update", SCREEN_W / 2, SCREEN_H / 2 - 20);
    tft.setTextFont(2);
    tft.drawString("Do not power off", SCREEN_W / 2, SCREEN_H / 2 + 20);
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    static int lastPct = -1;
    int pct = progress * 100 / total;
    if (pct != lastPct) {
      lastPct = pct;
      tft.fillRect(10, SCREEN_H / 2 + 50, SCREEN_W - 20, 16, TFT_DARKGREY);
      tft.fillRect(10, SCREEN_H / 2 + 50, (SCREEN_W - 20) * pct / 100, 16, TFT_GREEN);
    }
  });
  ArduinoOTA.begin();

  // MQTT
  mqtt.setBufferSize(512);   // needed for discovery payloads
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  connectMqtt();
  publishDiscovery();

  // First sensor read
  readSensors();

  // Draw the static UI chrome and fill in initial values
  drawStaticUI();
  updateValues();

  lastSensor  = millis();
  lastDisplay = millis();
  lastMqtt    = millis();
}


// ══════════════════════════════════════════════════════════════════════════
void loop() {
  ArduinoOTA.handle();
  mqtt.loop();

  unsigned long now = millis();

  if (now - lastSensor >= SENSOR_INTERVAL) {
    lastSensor = now;
    readSensors();
  }

  if (now - lastDisplay >= DISPLAY_INTERVAL) {
    lastDisplay = now;
    updateValues();
  }

  if (now - lastMqtt >= MQTT_INTERVAL) {
    lastMqtt = now;
    if (!mqtt.connected()) connectMqtt();
    publishState();
  }
}


// ══════════════════════════════════════════════════════════════════════════
// ── Sensor reading ────────────────────────────────────────────────────────
void readSensors() {
  float tc = bmp.readTemperature();         // °C from BMP180
  g_temp_f   = tc * 9.0f / 5.0f + 32.0f;  // convert to °F
  g_pressure = bmp.readPressure() / 100.0f; // Pa → hPa

  float h = dht.readHumidity();
  if (!isnan(h)) g_humidity = h;            // keep last good reading on failure

  if (lightMeter.measurementReady()) {
    g_lux = lightMeter.readLightLevel();
  }

  Serial.printf("T: %.1f°F  H: %.0f%%  P: %.1f hPa  Lux: %.0f\n",
    g_temp_f, g_humidity, g_pressure, g_lux);
}


// ══════════════════════════════════════════════════════════════════════════
// ── Static UI (drawn once at startup) ────────────────────────────────────
void drawStaticUI() {
  tft.fillScreen(C_BG);

  // ── Header bar ───────────────────────────────────────────────────────
  tft.fillRect(0, Y_HEADER_TOP, SCREEN_W, Y_HEADER_BOT - Y_HEADER_TOP + 1, C_HEADER_BG);
  tft.setTextFont(4);
  tft.setTextColor(C_HEADER_FG, C_HEADER_BG);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("AIR QUALITY", SCREEN_W / 2, Y_HEADER_TOP + 22);
  // Orange accent line at bottom of header
  tft.fillRect(0, Y_HEADER_BOT - 2, SCREEN_W, 3, C_ACCENT);

  // ── Section dividers ─────────────────────────────────────────────────
  tft.fillRect(0, Y_DIV1, SCREEN_W, 2, C_DIVIDER);
  tft.fillRect(0, Y_DIV2, SCREEN_W, 2, C_DIVIDER);

  // ── Section labels ───────────────────────────────────────────────────
  tft.setTextFont(2);    // 16 px
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(C_LABEL, C_BG);
  tft.drawString("TEMPERATURE", 52, Y_TEMP_TOP + 6);
  tft.setTextColor(C_LABEL, C_BG);
  tft.drawString("HUMIDITY",    52, Y_HUMID_TOP + 6);
  tft.setTextColor(C_LABEL, C_BG);
  tft.drawString("PRESSURE",   10, Y_PRESS_TOP + 6);

  // ── Icons ────────────────────────────────────────────────────────────
  drawThermometer(18, Y_TEMP_TOP  + 14, C_TEMP);
  drawWaterDrop  (18, Y_HUMID_TOP + 14, C_HUMID);

  // ── Pressure bar graph background + tick marks ───────────────────────
  tft.fillRect(BAR_X, BAR_Y, BAR_W, BAR_H, C_BAR_BG);

  tft.setTextFont(1);    // 8 px for tick labels
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(C_LABEL, C_BG);

  for (int p = (int)PRESS_MIN; p <= (int)PRESS_MAX; p += 10) {
    int tx = BAR_X + (int)((p - PRESS_MIN) / (PRESS_MAX - PRESS_MIN) * BAR_W);
    tft.drawFastVLine(tx, BAR_Y - 4, 4, C_LABEL);
  }

  // Min and max labels
  tft.setTextDatum(TL_DATUM);
  tft.drawString("970",  BAR_X,           BAR_Y + BAR_H + 2);
  tft.setTextDatum(TR_DATUM);
  tft.drawString("1040", BAR_X + BAR_W,   BAR_Y + BAR_H + 2);
}


// ══════════════════════════════════════════════════════════════════════════
// ── Dynamic values (erased and redrawn on each refresh) ──────────────────
void updateValues() {
  char buf[20];

  // ── Temperature ───────────────────────────────────────────────────────
  // Erase value area (max "185.0 °F" footprint: ~185 px wide, 56 px tall)
  tft.fillRect(50, Y_TEMP_TOP + 26, SCREEN_W - 52, 58, C_BG);

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(C_TEMP, C_BG);

  if (!isnan(g_temp_f)) {
    tft.setTextFont(6);   // 48 px — digits only
    snprintf(buf, sizeof(buf), "%.1f", g_temp_f);
    int tw = tft.textWidth(buf);
    tft.drawString(buf, 52, Y_TEMP_TOP + 30);

    // Degree symbol: small hand-drawn circle
    int ox = 52 + tw + 5;
    int oy = Y_TEMP_TOP + 35;
    tft.drawCircle(ox, oy, 4, C_TEMP);

    // "F" in font 4 (26 px) as suffix
    tft.setTextFont(4);
    tft.setTextColor(C_TEMP, C_BG);
    tft.drawString("F", ox + 8, Y_TEMP_TOP + 44);
  } else {
    tft.setTextFont(4);
    tft.drawString("--", 52, Y_TEMP_TOP + 42);
  }

  // ── Humidity ──────────────────────────────────────────────────────────
  tft.fillRect(50, Y_HUMID_TOP + 26, SCREEN_W - 52, 58, C_BG);

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(C_HUMID, C_BG);

  if (!isnan(g_humidity)) {
    tft.setTextFont(6);
    snprintf(buf, sizeof(buf), "%.0f", g_humidity);
    int hw = tft.textWidth(buf);
    tft.drawString(buf, 52, Y_HUMID_TOP + 30);

    // "%" suffix
    tft.setTextFont(4);
    tft.setTextColor(C_HUMID, C_BG);
    tft.drawString("%", 52 + hw + 6, Y_HUMID_TOP + 44);
  } else {
    tft.setTextFont(4);
    tft.drawString("--", 52, Y_HUMID_TOP + 42);
  }

  // ── Pressure ──────────────────────────────────────────────────────────
  // Erase value area (bar is handled separately)
  tft.fillRect(0, Y_PRESS_TOP + 24, SCREEN_W, BAR_Y - (Y_PRESS_TOP + 24), C_BG);

  tft.setTextDatum(TL_DATUM);

  if (!isnan(g_pressure)) {
    bool warn = (g_pressure < PRESS_LO || g_pressure > PRESS_HI);
    uint16_t pc = warn ? C_PRESS_WARN : C_PRESS;

    tft.setTextFont(4);
    tft.setTextColor(pc, C_BG);
    snprintf(buf, sizeof(buf), "%.1f hPa", g_pressure);
    tft.drawString(buf, 10, Y_PRESS_TOP + 27);

    // Bar graph
    tft.fillRect(BAR_X, BAR_Y, BAR_W, BAR_H, C_BAR_BG);
    float ratio = constrain(
      (g_pressure - PRESS_MIN) / (PRESS_MAX - PRESS_MIN), 0.0f, 1.0f);
    int fillW = (int)(ratio * BAR_W);
    if (fillW > 0) {
      tft.fillRect(BAR_X, BAR_Y, fillW, BAR_H, pc);
    }
  } else {
    tft.setTextFont(4);
    tft.setTextColor(C_PRESS, C_BG);
    tft.drawString("--", 10, Y_PRESS_TOP + 27);
    tft.fillRect(BAR_X, BAR_Y, BAR_W, BAR_H, C_BAR_BG);
  }
}


// ══════════════════════════════════════════════════════════════════════════
// ── Icons (drawn once by drawStaticUI) ───────────────────────────────────

/**
 * Thermometer icon centered at x=cx, top of stem at y_top.
 * Total height: ~80 px.
 */
void drawThermometer(int cx, int y_top, uint16_t color) {
  const int stemW  = 9;
  const int stemH  = 58;
  const int bulbR  = 11;
  const int stemX  = cx - stemW / 2;
  const int bulbCY = y_top + stemH + bulbR - 3;

  // Outer stem + bulb
  tft.fillRoundRect(stemX, y_top, stemW, stemH, 4, color);
  tft.fillCircle(cx, bulbCY, bulbR, color);

  // Inner channel (mercury tube)
  tft.fillRect(stemX + 2, y_top + 6, stemW - 4, stemH - 6, C_BG);

  // Mercury fill — bottom third of tube
  int fillH = stemH / 3;
  tft.fillRect(stemX + 2, y_top + stemH - fillH, stemW - 4, fillH, color);

  // Inner bulb (dark ring + colored center)
  tft.fillCircle(cx, bulbCY, bulbR - 3, C_BG);
  tft.fillCircle(cx, bulbCY, bulbR - 5, color);
}

/**
 * Water-drop icon centered at x=cx, tip at y_top.
 * Total height: ~70 px.
 */
void drawWaterDrop(int cx, int y_top, uint16_t color) {
  const int r       = 12;
  const int bulbCY  = y_top + 57;   // centre of the round bulb

  // Filled circle (bulb)
  tft.fillCircle(cx, bulbCY, r, color);

  // Tapering triangle from tip down to the top of the bulb
  int triBottom = bulbCY - r + 4;   // overlap circle edge slightly
  int triTop    = y_top;
  int triH      = triBottom - triTop;

  for (int dy = 0; dy <= triH; dy++) {
    int hw = (int)(r * (float)dy / triH);
    tft.drawFastHLine(cx - hw, triTop + dy, 2 * hw + 1, color);
  }
}


// ══════════════════════════════════════════════════════════════════════════
// ── WiFi ──────────────────────────────────────────────────────────────────
void connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi connecting");

  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) {
    delay(500);
    Serial.print('.');
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nIP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\nWiFi failed — running offline");
  }
}


// ══════════════════════════════════════════════════════════════════════════
// ── MQTT ──────────────────────────────────────────────────────────────────
void connectMqtt() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (mqtt.connected()) return;

  Serial.print("MQTT connecting");
  for (int i = 0; i < 5 && !mqtt.connected(); i++) {
    if (mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS)) {
      Serial.println(" OK");
    } else {
      Serial.printf(" failed (rc=%d) retrying\n", mqtt.state());
      delay(2000);
    }
  }
}

/**
 * Publish Home Assistant MQTT auto-discovery configs (retained).
 * HA will create sensor entities automatically once these arrive.
 */
void publishDiscovery() {
  if (!mqtt.connected()) return;

  // Reusable buffers
  char topic[128];
  char payload[480];

  // Helper: device block shared by all entities
  // (defined once to avoid repetition in snprintf)
  const char *devBlock =
    "\"device\":{"
      "\"identifiers\":[\"" MQTT_CLIENT_ID "\"],"
      "\"name\":\"Environment Monitor\","
      "\"model\":\"ESP32 + ILI9341\","
      "\"manufacturer\":\"DIY\""
    "}";

  // ── Temperature ──────────────────────────────────────────────────────
  snprintf(topic, sizeof(topic),
    "%s/sensor/env_monitor_temp/config", MQTT_DISCOVERY_PREFIX);
  snprintf(payload, sizeof(payload),
    "{"
      "\"name\":\"Temperature\","
      "\"device_class\":\"temperature\","
      "\"state_topic\":\"" MQTT_STATE_TOPIC "\","
      "\"value_template\":\"{{ value_json.temperature | round(1) }}\","
      "\"unit_of_measurement\":\"\xc2\xb0" "F\","   // UTF-8 degree + F
      "\"unique_id\":\"env_monitor_temp\","
      "%s"
    "}", devBlock);
  mqtt.publish(topic, payload, true);

  // ── Humidity ─────────────────────────────────────────────────────────
  snprintf(topic, sizeof(topic),
    "%s/sensor/env_monitor_humid/config", MQTT_DISCOVERY_PREFIX);
  snprintf(payload, sizeof(payload),
    "{"
      "\"name\":\"Humidity\","
      "\"device_class\":\"humidity\","
      "\"state_topic\":\"" MQTT_STATE_TOPIC "\","
      "\"value_template\":\"{{ value_json.humidity | round(0) }}\","
      "\"unit_of_measurement\":\"%%\","
      "\"unique_id\":\"env_monitor_humid\","
      "%s"
    "}", devBlock);
  mqtt.publish(topic, payload, true);

  // ── Pressure ─────────────────────────────────────────────────────────
  snprintf(topic, sizeof(topic),
    "%s/sensor/env_monitor_press/config", MQTT_DISCOVERY_PREFIX);
  snprintf(payload, sizeof(payload),
    "{"
      "\"name\":\"Pressure\","
      "\"device_class\":\"atmospheric_pressure\","
      "\"state_topic\":\"" MQTT_STATE_TOPIC "\","
      "\"value_template\":\"{{ value_json.pressure | round(1) }}\","
      "\"unit_of_measurement\":\"hPa\","
      "\"unique_id\":\"env_monitor_press\","
      "%s"
    "}", devBlock);
  mqtt.publish(topic, payload, true);

  // ── Illuminance ───────────────────────────────────────────────────────
  snprintf(topic, sizeof(topic),
    "%s/sensor/env_monitor_lux/config", MQTT_DISCOVERY_PREFIX);
  snprintf(payload, sizeof(payload),
    "{"
      "\"name\":\"Illuminance\","
      "\"device_class\":\"illuminance\","
      "\"state_topic\":\"" MQTT_STATE_TOPIC "\","
      "\"value_template\":\"{{ value_json.lux | round(0) }}\","
      "\"unit_of_measurement\":\"lx\","
      "\"unique_id\":\"env_monitor_lux\","
      "%s"
    "}", devBlock);
  mqtt.publish(topic, payload, true);

  Serial.println("MQTT discovery published");
}

/**
 * Publish current sensor readings as a single JSON state message.
 */
void publishState() {
  if (!mqtt.connected()) return;

  char payload[128];
  snprintf(payload, sizeof(payload),
    "{\"temperature\":%.1f,\"humidity\":%.0f,\"pressure\":%.1f,\"lux\":%.0f}",
    isnan(g_temp_f)   ? 0.0f : g_temp_f,
    isnan(g_humidity) ? 0.0f : g_humidity,
    isnan(g_pressure) ? 0.0f : g_pressure,
    isnan(g_lux)      ? 0.0f : g_lux);

  mqtt.publish(MQTT_STATE_TOPIC, payload);
  Serial.printf("MQTT state: %s\n", payload);
}

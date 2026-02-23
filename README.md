# Environment Monitor

ESP32-based air quality and environmental monitor with a 3.2" ILI9341 TFT display
and Home Assistant integration via MQTT.

## Hardware

| Component | Description |
|-----------|-------------|
| ESP32 DevKit-1 | ESP-WROOM-32, main controller |
| 3.2" TFT SPI 240×320 | ILI9341 driver, red PCB, 14-pin |
| BMP180 | Barometric pressure + temperature (I²C) |
| DHT11 | Humidity sensor (single-wire) |
| BH1750 | Light sensor (I²C — published to HA, not shown on display) |

## Display

Dark-themed portrait layout with drawn icons and a live pressure bar graph:

- **Temperature** (°F, orange) — BMP180
- **Humidity** (%, cyan) — DHT11
- **Pressure** (hPa, green/orange) — BMP180, with a 970–1040 hPa bar graph
  (turns orange when outside the normal 1005–1025 hPa band)

## Wiring

### TFT Display (8 wires — do not connect SDO or touch wires)

| TFT Pin | ESP32 Pin | Notes |
|---------|-----------|-------|
| VCC | 3V3 | |
| GND | GND | |
| CS | D33 (GPIO33) | Not a strapping pin |
| RESET | D4 (GPIO4) | |
| DC/RS | D26 (GPIO26) | Not a strapping pin |
| SDI/MOSI | D23 (GPIO23) | |
| SCK | D18 (GPIO18) | |
| LED | D32 (GPIO32) | Backlight — controlled by firmware |
| SDO / T_IRQ | not connected | |

### Sensors

| Sensor | ESP32 Pin | Notes |
|--------|-----------|-------|
| BMP180 SDA | D21 (GPIO21) | Shared I²C bus |
| BMP180 SCL | D22 (GPIO22) | Shared I²C bus |
| BMP180 VCC | 3V3 | |
| BMP180 GND | GND | |
| BH1750 SDA | D21 (GPIO21) | Shared I²C bus |
| BH1750 SCL | D22 (GPIO22) | Shared I²C bus |
| BH1750 VCC | 3V3 | |
| BH1750 GND | GND | |
| BH1750 ADDR | GND | Sets I²C address to 0x23 |
| DHT11 DATA | D27 (GPIO27) | 10 kΩ pull-up to 3V3 required |
| DHT11 VCC | 3V3 | |
| DHT11 GND | GND | |

> All devices run on **3.3 V only**.

## Arduino Setup

The sketch lives in `arduino/environment-monitor/`.

### Required libraries

Install all of these via **Arduino IDE → Tools → Manage Libraries**:

| Library | Author |
|---------|--------|
| TFT_eSPI | Bodmer |
| Adafruit BMP085 Library | Adafruit |
| Adafruit Unified Sensor | Adafruit |
| DHT sensor library | Adafruit |
| BH1750 | Christopher Laws |
| PubSubClient | Nick O'Leary |

### Board setup

1. In Arduino IDE, add the ESP32 board package if you haven't already:
   **File → Preferences → Additional boards manager URLs:**
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
2. **Tools → Board → ESP32 Arduino → ESP32 Dev Module**
3. **Tools → Upload Speed → 921600** (or lower if uploads fail)
4. **Tools → Partition Scheme → Default** (or Huge APP if needed)

### First flash (USB)

1. Copy `arduino/environment-monitor/config.h.example` to
   `arduino/environment-monitor/config.h` and fill in:
   - WiFi SSID and password
   - OTA password
   - MQTT broker address, username, and password

2. Open `arduino/environment-monitor/environment-monitor.ino` in Arduino IDE.

3. Select the correct **Tools → Port**, then click **Upload**.

4. All subsequent updates can be done wirelessly via OTA —
   the device appears in **Tools → Port** as `env-monitor` once on the network.

### Note on TFT_eSPI pin configuration

`User_Setup.h` in the sketch folder overrides the library's default pin config.
**Do not edit** the `User_Setup.h` inside the TFT_eSPI library folder —
the one in this sketch folder takes precedence automatically.

## Home Assistant

The device publishes MQTT auto-discovery configs on startup, so HA creates the
sensor entities automatically. Make sure:

- **Mosquitto broker** (or any MQTT broker) is running and reachable
- The credentials in `config.h` match a user in your broker
- HA has the **MQTT integration** enabled
  (**Settings → Devices & Services → Add Integration → MQTT**)

### Entities created

| Entity | Unit | Source |
|--------|------|--------|
| `sensor.temperature` | °F | BMP180 |
| `sensor.humidity` | % | DHT11 |
| `sensor.pressure` | hPa | BMP180 |
| `sensor.illuminance` | lx | BH1750 |

All four roll up under a single **Environment Monitor** device entry in HA.

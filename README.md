# Environment Monitor

ESP32-based air quality and environmental monitor using ESPHome, with a 3.2" TFT display and Home Assistant integration.

## Hardware

| Component | Description |
|-----------|-------------|
| ESP32 DevKit-1 | ESP-WROOM-32, main controller |
| 3.2" TFT SPI 240x320 | ILI9341, red PCB, 14-pin |
| BMP180 | Barometric pressure + temperature (I²C) |
| DHT11 | Humidity sensor (single-wire) |
| BH1750 | Light sensor (I²C, read but not displayed) |

## Display

Shows three readings on a dark background with drawn icons:

- 🌡 **Temperature** (°F) — BMP180
- 💧 **Humidity** (%) — DHT11
- **Pressure** (hPa) — BMP180, with bar graph and dynamic gauge needle

## Wiring

### TFT Display (8 wires, no touch)

| TFT Pin | ESP32 Pin |
|---------|-----------|
| VCC | 3V3 |
| GND | GND |
| CS | D15 |
| RESET | D4 |
| DC/RS | D26 |
| SDI/MOSI | D23 |
| SCK | D18 |
| LED | D32 |
| SDO–T_IRQ | not connected |

### Sensors

| Pin | ESP32 |
|-----|-------|
| BMP180 SDA | D21 |
| BMP180 SCL | D22 |
| BMP180 VCC | 3V3 |
| BMP180 GND | GND |
| BH1750 SDA | D21 (shared) |
| BH1750 SCL | D22 (shared) |
| BH1750 VCC | 3V3 |
| BH1750 GND | GND |
| BH1750 ADDR | GND |
| DHT11 DATA | D27 |
| DHT11 VCC | 3V3 |
| DHT11 GND | GND |

> DHT11: add a 10kΩ pull-up resistor between VCC and DATA.
> All devices run on **3.3V only**.

## Setup

1. Install ESPHome: `pip install esphome`
2. Copy `secrets.yaml.example` to `secrets.yaml` and fill in your credentials
3. Generate an API key:
   ```bash
   python3 -c "import base64,os; print(base64.b64encode(os.urandom(32)).decode())"
   ```
4. First flash via USB:
   ```bash
   esphome run environment-monitor.yaml
   ```
5. All subsequent updates are OTA — no USB required

## Home Assistant

Once running, the device is discovered automatically via mDNS. Accept it in **Settings → Devices & Services**.

Entities exposed:

| Entity | Source |
|--------|--------|
| `sensor.temperature` | BMP180 (°F) |
| `sensor.pressure` | BMP180 (hPa) |
| `sensor.humidity` | DHT11 (%) |
| `sensor.dht_temperature` | DHT11 (°F) |
| `sensor.illuminance` | BH1750 (lx) |

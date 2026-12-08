# ESP8266 DHT22 Offline-Resilient Logger

NodeMCU ESP8266 sensor node that reads temperature and humidity (DHT22), displays live values on a 16x2 I2C LCD, and sends telemetry to a local PHP/MySQL server over HTTP. If Wi-Fi or the server is unreachable, readings are buffered locally in LittleFS and automatically resent on reconnect (store-and-forward).

## Hardware

- NodeMCU ESP8266
- DHT22 temperature & humidity sensor (data pin `D4`)
- 16x2 I2C LCD display (`SDA` -> `D2`, `SCL` -> `D1`, address `0x27`)
- Breadboard and jumper wires

## Libraries

- `ESP8266WiFi`
- `ESP8266HTTPClient`
- `LiquidCrystal_I2C`
- `DHT sensor library`
- `LittleFS`

## How It Works

1. Reads temperature and humidity continuously and updates the 16x2 LCD in real time.
2. Every 30 seconds, sends the latest sensor reading to the PHP/MySQL backend over HTTP.
3. If the HTTP request or Wi-Fi connection fails, appends the reading to `/buffer.txt` inside LittleFS flash storage.
4. Once connectivity is restored, flushes and resends all buffered records in order.

## Setup

1. Open `esp8266_dht22_logger/esp8266_dht22_logger.ino` in Arduino IDE.
2. Replace `YOUR_WIFI_SSID`, `YOUR_WIFI_PASSWORD`, and `YOUR_SERVER_IP` with your local network details.
3. Upload the sketch to the NodeMCU ESP8266 board.

## Limitations & Next Steps

- Uses plain HTTP; production deployments should use HTTPS/TLS and token-based device authentication.
- `/buffer.txt` does not yet enforce a maximum file size cap during extended network outages.
- Next step: add a simple web dashboard with temperature threshold alerts and device heartbeat status.

ؤ
# Gas & CO Monitor (ESP32-S2 Mini)

CO and combustible gas monitoring system built on **ESP32-S2 Mini** with an **MQ-9** sensor, **DHT22** temperature/humidity sensor, **SSD1306** OLED display, buzzer, NC mute switch, and optional **Blynk** telemetry.

## Hardware & Pinout
- **MCU:** ESP32-S2 Mini (13-bit ADC, `0-8191`, `ADC_11db`)
- **MQ-9 AO:** `GPIO10`
- **I2C (SSD1306):** `SDA = GPIO11`, `SCL = GPIO9` (`0x3C`)
- **Buzzer:** `GPIO16`
- **NC Mute Button:** `GPIO21` (`INPUT_PULLUP`)
- **DHT22:** `GPIO38` (`DHTesp`)

## Local Credentials Setup
1. Copy `firmware/gas_monitor_esp32s2/secrets.h.example` to `secrets.h` next to the `.ino` file.
2. Fill in your Blynk template/auth values and Wi-Fi SSID/password locally.
3. Keep `secrets.h` ignored via `.gitignore` (never commit secrets to GitHub).

## Safety Note
MQ-9 is a semiconductor gas sensor requiring heater stabilization and environmental context; do not rely on an uncertified prototype as the sole life-safety detector for CO or city gas leaks.

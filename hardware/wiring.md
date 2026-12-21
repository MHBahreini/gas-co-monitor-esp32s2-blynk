# Wiring Notes

| Signal | ESP32-S2 Mini Pin | Notes |
| --- | --- | --- |
| MQ-9 AO | `GPIO10` | 13-bit ADC (`0-8191`), `ADC_11db` |
| I2C SDA | `GPIO11` | SSD1306 OLED |
| I2C SCL | `GPIO9` | SSD1306 OLED |
| Buzzer | `GPIO16` | Digital output |
| Mute (NC) | `GPIO21` | `INPUT_PULLUP`, common GND reference |
| DHT22 Data | `GPIO38` | `DHTesp` library |

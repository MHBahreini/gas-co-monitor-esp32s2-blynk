#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include "DHTesp.h"
#include "secrets.h"

#define BLYNK_PRINT Serial

// ===== پایه‌ها (ESP32-S2 Mini) =====
const int PIN_SDA    = 11;
const int PIN_SCL    = 9;
const int PIN_AO     = 10;
const int PIN_BUZZER = 16;
const int PIN_DHT    = 38;
const int PIN_MUTE   = 21;  // NC با INPUT_PULLUP (عادی: LOW، فشرده: HIGH)

// ===== نمایشگر =====
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ===== DHT22 =====
DHTesp dht;

// ===== آیکون وای‌فای 8x8 =====
const unsigned char wifi_icon[] PROGMEM = {
  0x18, 0x24, 0x42, 0x00, 0x18, 0x24, 0x00, 0x18
};

// ===== آستانه‌ها (مقیاس 13-bit ADC: 0-8191) =====
const int GAS_THRESHOLD = 600;
const int GAS_DANGER    = 900;
const int NUM_SAMPLES   = 10;

// ===== وضعیت هشدار =====
bool alarmLatched = false;
bool alarmMuted   = false;
unsigned long muteTime = 0;
const unsigned long MUTE_DURATION = 10000;
bool dataSendEnabled = false;

// ===== Wi-Fi و Blynk =====
unsigned long lastWiFiAttempt = 0;
const unsigned long WIFI_RETRY_INTERVAL = 10000;
bool wifiConnected = false;

// ===== بازر =====
unsigned long lastBuzzerToggle = 0;
bool buzzerState = false;

BlynkTimer timer;

int readGasFiltered() {
  int samples[NUM_SAMPLES];
  for (int i = 0; i < NUM_SAMPLES; i++) {
    samples[i] = analogRead(PIN_AO);
  }
  for (int i = 0; i < NUM_SAMPLES - 1; i++) {
    for (int j = i + 1; j < NUM_SAMPLES; j++) {
      if (samples[i] > samples[j]) {
        int temp = samples[i];
        samples[i] = samples[j];
        samples[j] = temp;
      }
    }
  }
  return samples[NUM_SAMPLES / 2];
}

void controlBuzzer(int gasValue) {
  if (alarmMuted) {
    if (millis() - muteTime < MUTE_DURATION) {
      digitalWrite(PIN_BUZZER, LOW);
      return;
    } else {
      alarmMuted = false;
      Serial.println("Mute expired");
    }
  }

  if (alarmLatched) {
    digitalWrite(PIN_BUZZER, HIGH);
    return;
  }

  if (gasValue >= GAS_DANGER) {
    alarmLatched = true;
    digitalWrite(PIN_BUZZER, HIGH);
    Serial.println("DANGER LATCHED!");
    return;
  }

  if (gasValue >= GAS_THRESHOLD) {
    int interval = map(gasValue, GAS_THRESHOLD, GAS_DANGER, 800, 150);
    interval = constrain(interval, 150, 800);
    if (millis() - lastBuzzerToggle >= (unsigned long)interval) {
      lastBuzzerToggle = millis();
      buzzerState = !buzzerState;
      digitalWrite(PIN_BUZZER, buzzerState ? HIGH : LOW);
    }
    return;
  }

  digitalWrite(PIN_BUZZER, LOW);
  buzzerState = false;
}

void updateDisplay(int gasValue, float temp, float hum, bool warming) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // خط اول: وضعیت و آیکون وای‌فای
  display.setCursor(0, 0);
  if (warming) {
    display.print("Warming up...");
  } else if (alarmMuted) {
    display.print("MUTED (10s)");
  } else if (alarmLatched) {
    display.print("DANGER! LATCHED");
  } else if (gasValue >= GAS_DANGER) {
    display.print("DANGER!");
  } else if (gasValue >= GAS_THRESHOLD) {
    display.print("WARNING");
  } else {
    display.print("SAFE");
  }

  if (WiFi.status() == WL_CONNECTED) {
    display.drawBitmap(100, 0, wifi_icon, 8, 8, SSD1306_WHITE);
  }

  // خط دوم: دما و رطوبت
  display.setTextSize(2);
  display.setCursor(0, 16);
  if (!isnan(temp) && !isnan(hum)) {
    display.print(temp, 1);
    display.print("C ");
    display.print(hum, 0);
    display.print("%");
  } else {
    display.print("--C --%");
  }

  // خط سوم: ADC
  display.setTextSize(1);
  display.setCursor(0, 40);
  display.print("ADC: ");
  display.print(gasValue);

  // خط چهارم: میله وضعیت
  int barWidth = map(gasValue, 0, GAS_DANGER, 0, 120);
  barWidth = constrain(barWidth, 0, 120);
  display.drawRect(0, 54, 128, 8, SSD1306_WHITE);
  display.fillRect(0, 54, barWidth, 8, SSD1306_WHITE);

  display.display();
}

void sendToBlynk() {
  if (!dataSendEnabled || !Blynk.connected()) return;

  int gasValue = readGasFiltered();
  TempAndHumidity data = dht.getTempAndHumidity();

  Blynk.virtualWrite(V0, gasValue);
  if (!isnan(data.temperature) && !isnan(data.humidity) && dht.getStatus() == DHTesp::ERROR_NONE) {
    Blynk.virtualWrite(V1, data.temperature);
    Blynk.virtualWrite(V2, data.humidity);
  }
  Blynk.virtualWrite(V5, alarmLatched ? 1 : 0);
  Serial.println("Data sent to Blynk");
}

BLYNK_WRITE(V3) {
  dataSendEnabled = param.asInt();
  Serial.print("Data send: ");
  Serial.println(dataSendEnabled ? "ON" : "OFF");
}

BLYNK_WRITE(V4) {
  if (param.asInt() == 1) {
    alarmMuted = true;
    muteTime = millis();
    alarmLatched = false;
    digitalWrite(PIN_BUZZER, LOW);
    Serial.println("Muted (Blynk)");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("Gas Monitor (ESP32-S2 Mini)");

  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_MUTE, INPUT_PULLUP);

  analogReadResolution(13);
  analogSetAttenuation(ADC_11db);

  Wire.setPins(PIN_SDA, PIN_SCL);
  Wire.begin();

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("SSD1306 not found!");
  }
  display.clearDisplay();
  display.display();

  dht.setup(PIN_DHT, DHTesp::DHT22);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.println("WiFi connection initiated...");

  Blynk.config(BLYNK_AUTH_TOKEN);
  timer.setInterval(30000L, sendToBlynk);

  for (int i = 10; i > 0; i--) {
    updateDisplay(0, NAN, NAN, true);
    delay(1000);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Gas Monitor");
  display.setCursor(0, 20);
  display.println("Ready!");
  display.display();
  delay(1000);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiConnected) {
      wifiConnected = true;
      Serial.println("WiFi Connected!");
    }
    if (!Blynk.connected()) {
      Blynk.connect(1000);
    } else {
      Blynk.run();
      timer.run();
    }
  } else {
    if (wifiConnected) {
      wifiConnected = false;
      Serial.println("WiFi Lost!");
    }
    if (millis() - lastWiFiAttempt > WIFI_RETRY_INTERVAL) {
      lastWiFiAttempt = millis();
      Serial.println("Retrying WiFi...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }

  int gasValue = readGasFiltered();

  bool buzzerActive = (alarmLatched || (gasValue >= GAS_THRESHOLD && !alarmMuted));
  static bool lastMuteState = LOW;
  static unsigned long lastMutePress = 0;
  bool muteState = digitalRead(PIN_MUTE);

  if (buzzerActive && muteState == HIGH && lastMuteState == LOW) {
    if (millis() - lastMutePress > 300) {
      lastMutePress = millis();
      alarmMuted = true;
      muteTime = millis();
      alarmLatched = false;
      digitalWrite(PIN_BUZZER, LOW);
      Serial.println("Muted for 10s");
    }
  }
  lastMuteState = muteState;

  static unsigned long lastDHT = 0;
  static float temp = NAN, hum = NAN;
  if (millis() - lastDHT > 2000) {
    lastDHT = millis();
    TempAndHumidity data = dht.getTempAndHumidity();
    if (dht.getStatus() == DHTesp::ERROR_NONE) {
      temp = data.temperature;
      hum = data.humidity;
    } else {
      Serial.print("DHT Error: ");
      Serial.println(dht.getStatusString());
    }
  }

  controlBuzzer(gasValue);
  updateDisplay(gasValue, temp, hum, false);

  static unsigned long lastSerial = 0;
  if (millis() - lastSerial > 500) {
    lastSerial = millis();
    Serial.print("ADC: ");
    Serial.print(gasValue);
    if (alarmMuted) Serial.println("  MUTED");
    else if (alarmLatched) Serial.println("  DANGER LATCHED");
    else if (gasValue >= GAS_DANGER) Serial.println("  DANGER!");
    else if (gasValue >= GAS_THRESHOLD) Serial.println("  WARNING");
    else Serial.println("  SAFE");
  }

  delay(50);
}

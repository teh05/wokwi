/**
 * Tilapia Pond Monitoring — Wokwi ESP32
 * Pot sensors: Temp 22-80C, pH 4-10 (normal 6-7), TDS turbidity proxy
 */
#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#if __has_include("config.h")
#include "config.h"
#endif

#ifndef MQTT_HOST
#define MQTT_HOST "192.168.1.100"
#endif
#ifndef MQTT_PORT
#define MQTT_PORT 1883
#endif
#ifndef TB_ACCESS_TOKEN
#define TB_ACCESS_TOKEN "YOUR_THINGSBOARD_ACCESS_TOKEN"
#endif

static const int PIN_TEMP_ADC = 32;
static const int PIN_PH_ADC = 34;
static const int PIN_TDS_ADC = 35;
static const int PIN_RELAY = 25;
static const int PIN_BUZZER = 26;
static const int PIN_LED_A = 18;
static const int PIN_LED_B = 19;
static const int RELAY_ON = LOW;
static const int RELAY_OFF = HIGH;

// Temperature (C) — full slider 22 .. 80
static const float TEMP_MIN_C = 22.0f;
static const float TEMP_MAX_C = 80.0f;
static const float TEMP_HIGH_C = 34.0f;

// pH — slider 4 .. 10 (normal tilapia ~6-7)
static const float PH_MIN = 4.0f;
static const float PH_MAX = 10.0f;
static const float PH_NORMAL_LO = 6.0f;
static const float PH_NORMAL_HI = 7.0f;
static const float PH_CRITICAL_LOW = 6.5f;
static const float PH_EXTREME_ACID = 4.0f;
static const float PH_EXTREME_BASE = 8.0f;

// TDS (ppm) — proxy kekeruhan / turbidity
static const float TDS_MAX_PPM = 2500.0f;
static const float TDS_CLEAR_PPM = 500.0f;
static const float TDS_TURBID_PPM = 900.0f;

static const int TREND_WINDOW = 5;
static const float TREND_MIN_DROP = 0.02f;

static const unsigned long INTERVAL_SENSOR = 500;
static const unsigned long INTERVAL_MQTT = 2000;
static const unsigned long INTERVAL_DISPLAY = 300;
static const unsigned long INTERVAL_MQTT_RETRY = 10000;

// Buzzer: Wokwi needs tone() frequency, not only digitalWrite
static const int BUZZER_FREQ_HZ = 2800;
static const unsigned long BUZZER_BEEP_MS = 300;
static const unsigned long LED_FLIP_MS = 350;

static const char *WIFI_SSID = "Wokwi-GUEST";
static const char *WIFI_PASS = "";
static const char *TB_TOPIC = "v1/devices/me/telemetry";

struct Telemetry {
  float temperature = 28.0f;
  float ph = 6.8f;
  float tds = 0.0f;
  bool pump = false;
  bool alarm = false;
  bool trendAlert = false;
  bool turbidAlert = false;
  bool phAcidAlert = false;
  bool phBaseAlert = false;
  bool tempHighAlert = false;
};

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
Adafruit_SSD1306 display(128, 64, &Wire, -1);

float phHistory[TREND_WINDOW];
uint8_t phCount = 0;
uint8_t phHead = 0;

Telemetry tele;
unsigned long lastSensor = 0;
unsigned long lastMqtt = 0;
unsigned long lastDisplay = 0;
unsigned long lastMqttRetry = 0;
bool mqttWarned = false;
bool displayDirty = true;
unsigned long lastBeepMs = 0;
unsigned long lastLedFlipMs = 0;
bool beepPhaseOn = false;
bool ledFlipPhase = false;

static float adcToTemp(int raw) {
  return TEMP_MIN_C + (raw / 4095.0f) * (TEMP_MAX_C - TEMP_MIN_C);
}

static float adcToPh(int raw) {
  return PH_MIN + (raw / 4095.0f) * (PH_MAX - PH_MIN);
}

static float adcToTds(int raw) {
  return (raw / 4095.0f) * TDS_MAX_PPM;
}

static void pushPh(float ph) {
  phHistory[phHead] = ph;
  phHead = (phHead + 1) % TREND_WINDOW;
  if (phCount < TREND_WINDOW) phCount++;
}

static bool detectNegativeTrend() {
  if (phCount < TREND_WINDOW) return false;
  for (int i = 0; i < TREND_WINDOW - 1; i++) {
    int a = (phHead + i) % TREND_WINDOW;
    int b = (phHead + i + 1) % TREND_WINDOW;
    if (phHistory[a] - phHistory[b] < TREND_MIN_DROP) return false;
  }
  return true;
}

static void stopBuzzer() {
  noTone(PIN_BUZZER);
  digitalWrite(PIN_BUZZER, LOW);
  beepPhaseOn = false;
}

static void stopAlertLeds() {
  digitalWrite(PIN_LED_A, LOW);
  digitalWrite(PIN_LED_B, LOW);
  ledFlipPhase = false;
}

static void updateFlipFlopLeds(bool abnormal) {
  if (!abnormal) {
    stopAlertLeds();
    return;
  }
  const unsigned long now = millis();
  if (now - lastLedFlipMs >= LED_FLIP_MS) {
    lastLedFlipMs = now;
    ledFlipPhase = !ledFlipPhase;
    digitalWrite(PIN_LED_A, ledFlipPhase ? HIGH : LOW);
    digitalWrite(PIN_LED_B, ledFlipPhase ? LOW : HIGH);
  }
}

static void updateBuzzer(bool alarmOn) {
  if (!alarmOn) {
    stopBuzzer();
    return;
  }
  const unsigned long now = millis();
  if (now - lastBeepMs >= BUZZER_BEEP_MS) {
    lastBeepMs = now;
    beepPhaseOn = !beepPhaseOn;
    if (beepPhaseOn) {
      tone(PIN_BUZZER, BUZZER_FREQ_HZ);
    } else {
      noTone(PIN_BUZZER);
    }
  }
}

static void setActuators(bool on) {
  if (tele.pump == on && tele.alarm == on) return;
  tele.pump = tele.alarm = on;
  digitalWrite(PIN_RELAY, on ? RELAY_ON : RELAY_OFF);
  if (!on) {
    stopBuzzer();
    stopAlertLeds();
  }
  displayDirty = true;
}

static void runEdgeLogic() {
  pushPh(tele.ph);
  tele.trendAlert = detectNegativeTrend();
  tele.tempHighAlert = tele.temperature > TEMP_HIGH_C;
  tele.phAcidAlert = (tele.ph <= PH_EXTREME_ACID) || (tele.ph < PH_CRITICAL_LOW);
  tele.phBaseAlert = tele.ph >= PH_EXTREME_BASE;
  tele.turbidAlert = tele.tds >= TDS_TURBID_PPM;

  const bool badWater = tele.phAcidAlert || tele.phBaseAlert || tele.turbidAlert ||
                        tele.trendAlert || tele.tempHighAlert;
  setActuators(badWater);
}

static bool mqttReady() {
  return strcmp(TB_ACCESS_TOKEN, "YOUR_THINGSBOARD_ACCESS_TOKEN") != 0 &&
         strcmp(TB_ACCESS_TOKEN, "PASTE_YOUR_DEVICE_ACCESS_TOKEN_HERE") != 0 &&
         strlen(TB_ACCESS_TOKEN) > 10;
}

static void connectWiFi() {
  Serial.printf("WiFi %s ...\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("WiFi OK %s\n", WiFi.localIP().toString().c_str());
  }
}

static bool connectMqttOnce() {
  if (!mqttReady() || WiFi.status() != WL_CONNECTED) return false;
  if (mqtt.connected()) return true;
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(512);
  if (mqtt.connect("wokwi-tilapia", TB_ACCESS_TOKEN, nullptr)) {
    Serial.println("MQTT connected");
    return true;
  }
  Serial.printf("MQTT fail rc=%d\n", mqtt.state());
  return false;
}

static void publishTelemetry() {
  if (!mqttReady()) {
    if (!mqttWarned) {
      mqttWarned = true;
      Serial.println(F("MQTT off: set TB_ACCESS_TOKEN in config.h"));
    }
    return;
  }
  if (!mqtt.connected() && !connectMqttOnce()) return;

  char buf[320];
  snprintf(buf, sizeof(buf),
           "{\"temperature\":%.1f,\"ph\":%.2f,\"tds\":%.0f,"
           "\"pump\":%s,\"alarm\":%s,\"trendAlert\":%s,"
           "\"turbidAlert\":%s,\"phAcidAlert\":%s,\"phBaseAlert\":%s,\"tempHighAlert\":%s}",
           tele.temperature, tele.ph, tele.tds,
           tele.pump ? "true" : "false", tele.alarm ? "true" : "false",
           tele.trendAlert ? "true" : "false", tele.turbidAlert ? "true" : "false",
           tele.phAcidAlert ? "true" : "false", tele.phBaseAlert ? "true" : "false",
           tele.tempHighAlert ? "true" : "false");

  if (mqtt.publish(TB_TOPIC, buf)) {
    Serial.printf("TB -> %s\n", buf);
  }
}

static void readSensors() {
  tele.temperature = adcToTemp(analogRead(PIN_TEMP_ADC));
  tele.ph = adcToPh(analogRead(PIN_PH_ADC));
  tele.tds = adcToTds(analogRead(PIN_TDS_ADC));
  runEdgeLogic();
  displayDirty = true;

  Serial.printf("T=%.1f pH=%.2f TDS=%.0f pump=%d acid=%d base=%d turb=%d\n",
                tele.temperature, tele.ph, tele.tds, tele.pump,
                tele.phAcidAlert, tele.phBaseAlert, tele.turbidAlert);
}

static void drawDisplay() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(F("Tilapia Monitor"));
  display.print(F("T:"));
  display.print(tele.temperature, 1);
  if (tele.tempHighAlert) display.print(F(" HOT"));
  display.println(F("C"));
  display.print(F("pH:"));
  display.print(tele.ph, 1);
  if (tele.ph <= PH_EXTREME_ACID) display.print(F(" ACID"));
  else if (tele.ph >= PH_EXTREME_BASE) display.print(F(" BASE"));
  else if (tele.ph >= PH_NORMAL_LO && tele.ph <= PH_NORMAL_HI) display.print(F(" OK"));
  display.println();
  display.print(F("TDS:"));
  display.print((int)tele.tds);
  if (tele.tds >= TDS_TURBID_PPM) display.println(F(" KERUH"));
  else if (tele.tds <= TDS_CLEAR_PPM) display.println(F(" JERNIH"));
  else display.println(F(" SEDANG"));
  display.print(tele.pump ? F("Pump:ON ") : F("Pump:OFF "));
  display.println(tele.alarm ? F("Alm:ON") : F("Alm:OFF"));
  if (tele.trendAlert) display.println(F("Trend!"));
  display.display();
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELAY, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED_A, OUTPUT);
  pinMode(PIN_LED_B, OUTPUT);
  stopBuzzer();
  stopAlertLeds();
  setActuators(false);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    display.println(F("Starting..."));
    display.display();
  }

  connectWiFi();
  connectMqttOnce();
  readSensors();
  Serial.println(F("Ranges: T 22-80C | pH 4-10 (normal 6-7) | TDS turbidity"));
}

void loop() {
  const unsigned long now = millis();
  updateBuzzer(tele.alarm);
  updateFlipFlopLeds(tele.alarm);

  if (now - lastSensor >= INTERVAL_SENSOR) {
    lastSensor = now;
    readSensors();
  }
  if (now - lastMqtt >= INTERVAL_MQTT) {
    lastMqtt = now;
    publishTelemetry();
  }
  if (displayDirty && now - lastDisplay >= INTERVAL_DISPLAY) {
    lastDisplay = now;
    displayDirty = false;
    drawDisplay();
  }
  if (mqtt.connected()) {
    mqtt.loop();
  } else if (mqttReady() && WiFi.status() == WL_CONNECTED &&
             now - lastMqttRetry >= INTERVAL_MQTT_RETRY) {
    lastMqttRetry = now;
    connectMqttOnce();
  }
}

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>

// ================= WIFI =================
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// ================= MQTT =================
const char* MQTT_SERVER = "broker.hivemq.com";
const int MQTT_PORT = 1883;

const char* TOPIC_TELEMETRY = "upnjatim/iot/2026/kelasB/kelompok6/telemetry";
const char* TOPIC_CONTROL   = "upnjatim/iot/2026/kelasB/kelompok6/control";

// ================= PIN =================
const int DHT_PIN = 15;
const int LED_PIN = 2;
const int BUZZER_PIN = 4;

// ================= THRESHOLD =================
const float BATAS_SUHU = 30.0;
const float BATAS_KELEMBAPAN = 80.0;

// ================= OBJECT =================
DHTesp dhtSensor;
WiFiClient espClient;
PubSubClient mqttClient(espClient);

// ================= STATE =================
unsigned long lastPublish = 0;
const unsigned long publishInterval = 5000;
bool manualLED = false;
bool alarmActive = false;
bool modeAuto = true;
int sampleNo = 0;

// ================= WIFI =================
void printWiFiStatus() {
  Serial.println("\n--- WIFI STATUS ---");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  Serial.println("-------------------\n");
}

void connectWiFi() {
  Serial.println("\n[WIFI] Starting connection...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int attempt = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    attempt++;
    if (attempt > 40) {
      Serial.println("\n[WIFI] FAILED TO CONNECT");
      return;
    }
  }
  Serial.println("\n[WIFI] CONNECTED!");
  printWiFiStatus();
}

// ================= BUZZER HELPER =================
void buzzerOn() {
  ledcSetup(0, 1200, 8);
  ledcAttachPin(BUZZER_PIN, 0);
  ledcWrite(0, 128);
}

void buzzerOff() {
  ledcWrite(0, 0);
  ledcDetachPin(BUZZER_PIN);
}

// ================= MQTT CALLBACK =================
void callback(char* topic, byte* payload, unsigned int length) {
  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();
  Serial.print("[MQTT] Received: ");
  Serial.println(message);

  if (message == "LED_ON") {
    manualLED = true;
    digitalWrite(LED_PIN, HIGH);
  }
  else if (message == "LED_OFF") {
    manualLED = false;
    digitalWrite(LED_PIN, LOW);
  }
  else if (message == "BUZZER_ON") {
    alarmActive = true;
    buzzerOn();
  }
  else if (message == "BUZZER_OFF") {
    alarmActive = false;
    buzzerOff();
  }
  else if (message == "AUTO") {
    modeAuto = true;
    manualLED = false;
    Serial.println("[MODE] AUTO aktif");
  }
  else if (message == "MANUAL") {
    modeAuto = false;
    Serial.println("[MODE] MANUAL aktif");
  }
  else if (message == "RESET_ALARM") {
    alarmActive = false;
    manualLED = false;
    buzzerOff();
    digitalWrite(LED_PIN, LOW);
    Serial.println("[ALARM] Reset!");
  }
}

// ================= MQTT RECONNECT =================
void reconnectMQTT() {
  while (!mqttClient.connected()) {
    Serial.println("[MQTT] Connecting...");
    String clientId = "esp32-kelompok6";
    if (mqttClient.connect(clientId.c_str())) {
      Serial.println("[MQTT] CONNECTED");
      mqttClient.subscribe(TOPIC_CONTROL);
    } else {
      Serial.print("[MQTT] FAILED rc=");
      Serial.println(mqttClient.state());
      delay(3000);
    }
  }
}

// ================= TELEMETRY =================
void publishTelemetry() {
  TempAndHumidity data = dhtSensor.getTempAndHumidity();
  if (isnan(data.temperature) || isnan(data.humidity)) {
    Serial.println("[DHT] FAILED read sensor");
    return;
  }

  sampleNo++;

  bool tempWarning = data.temperature > BATAS_SUHU;
  bool humWarning  = data.humidity > BATAS_KELEMBAPAN;
  bool warning     = tempWarning || humWarning;

  String warningReason = "NONE";
  if (tempWarning && humWarning) warningReason = "SUHU_DAN_KELEMBAPAN_TINGGI";
  else if (tempWarning)          warningReason = "SUHU_TINGGI";
  else if (humWarning)           warningReason = "KELEMBAPAN_TINGGI";

  // auto mode: LED & buzzer ikut sensor
  if (modeAuto && !manualLED) {
    digitalWrite(LED_PIN, warning ? HIGH : LOW);
    if (warning && !alarmActive) {
      alarmActive = true;
      buzzerOn();
    } else if (!warning && alarmActive) {
      alarmActive = false;
      buzzerOff();
    }
  }

  char payload[512];
  snprintf(payload, sizeof(payload),
    "{"
    "\"temp\":%.2f,"
    "\"hum\":%.2f,"
    "\"status\":\"%s\","
    "\"warning_reason\":\"%s\","
    "\"location\":\"Lab IoT UPN Jatim\","
    "\"sample_no\":%d,"
    "\"mode\":\"%s\","
    "\"uptime\":%lu"
    "}",
    data.temperature,
    data.humidity,
    warning ? "WARNING" : "NORMAL",
    warningReason.c_str(),
    sampleNo,
    modeAuto ? "AUTO" : "MANUAL",
    millis()
  );

  Serial.print("[MQTT] Publish: ");
  Serial.println(payload);
  mqttClient.publish(TOPIC_TELEMETRY, payload);
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  dhtSensor.setup(DHT_PIN, DHTesp::DHT22);
  connectWiFi();
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setCallback(callback);
  Serial.println("[SYSTEM] Setup done");
}

// ================= LOOP =================
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WIFI] disconnected -> reconnecting...");
    connectWiFi();
  }
  if (!mqttClient.connected()) reconnectMQTT();
  mqttClient.loop();

  if (millis() - lastPublish >= publishInterval) {
    lastPublish = millis();
    publishTelemetry();
  }
}
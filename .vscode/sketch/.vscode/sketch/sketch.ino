#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>

// ================= WIFI =================
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// ================= MQTT =================
const char* MQTT_SERVER = "broker.hivemq.com";
const int MQTT_PORT = 1883;

const char* TOPIC_TELEMETRY = "upnjatim/iot/kelasB/kelompok6/telemetry";
const char* TOPIC_CONTROL   = "upnjatim/iot/kelasB/kelompok6/control";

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

// ================= TIMER =================
unsigned long lastPublish = 0;
const unsigned long publishInterval = 5000;

// ================= DEBUG WIFI =================
void printWiFiStatus() {
  Serial.println("\n--- WIFI STATUS ---");
  Serial.print("Status: ");
  Serial.println(WiFi.status());
  Serial.print("SSID: ");
  Serial.println(WIFI_SSID);
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  Serial.println("-------------------\n");
}

// ================= WIFI CONNECT (DEBUG VERSION) =================
void connectWiFi() {
  Serial.println("\n[WIFI] Starting connection...");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD); // FIX: remove channel 6

  int attempt = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");

    attempt++;

    if (attempt % 10 == 0) {
      Serial.println("\n[WIFI] still connecting... check SSID/password or Wokwi network");
      Serial.print("Status code: ");
      Serial.println(WiFi.status());
    }

    // timeout safety
    if (attempt > 40) {
      Serial.println("\n[WIFI] FAILED TO CONNECT (TIMEOUT)");
      printWiFiStatus();
      return;
    }
  }

  Serial.println("\n[WIFI] CONNECTED!");
  printWiFiStatus();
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
    digitalWrite(LED_PIN, HIGH);
  } 
  else if (message == "LED_OFF") {
    digitalWrite(LED_PIN, LOW);
  } 
  else if (message == "BUZZER_ON") {
    tone(BUZZER_PIN, 1200);
  } 
  else if (message == "BUZZER_OFF") {
    noTone(BUZZER_PIN);
  }
}

// ================= MQTT RECONNECT =================
void reconnectMQTT() {
  while (!mqttClient.connected()) {

    Serial.println("[MQTT] Connecting...");

    String clientId = "ESP32-" + String(WiFi.macAddress());

    if (mqttClient.connect(clientId.c_str())) {
      Serial.println("[MQTT] CONNECTED");
      mqttClient.subscribe(TOPIC_CONTROL);
      Serial.print("[MQTT] Subscribed: ");
      Serial.println(TOPIC_CONTROL);

    } else {
      Serial.print("[MQTT] FAILED rc=");
      Serial.println(mqttClient.state());
      Serial.println("[MQTT] retry in 3s...");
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

  bool warning = (data.temperature > BATAS_SUHU ||
                  data.humidity > BATAS_KELEMBAPAN);

  digitalWrite(LED_PIN, warning ? HIGH : LOW);

  char payload[256];

  snprintf(payload, sizeof(payload),
    "{\"temp\":%.2f,\"hum\":%.2f,\"status\":\"%s\",\"uptime\":%lu}",
    data.temperature,
    data.humidity,
    warning ? "WARNING" : "NORMAL",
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

  // WIFI check
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WIFI] disconnected -> reconnecting...");
    connectWiFi();
  }

  // MQTT check
  if (!mqttClient.connected()) {
    reconnectMQTT();
  }

  mqttClient.loop();

  // publish interval
  if (millis() - lastPublish >= publishInterval) {
    lastPublish = millis();
    publishTelemetry();
  }
}
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ArduinoJson.h>

// ---------- Pins ----------
#define DHT_PIN    15
#define PIR_PIN    13
#define LDR_PIN    34
#define LED_PIN    2
#define BUZZER_PIN 4

// ---------- Config ----------
#define BUF_SIZE     64
#define SAMPLE_MS    2000
#define NODE_ID      "node1"

#define WIFI_SSID    "Wokwi-GUEST"
#define WIFI_PASS    ""
#define WIFI_CHANNEL 6

#define MQTT_HOST    "broker.hivemq.com"
#define MQTT_PORT    1883
#define TOPIC_PREFIX "rishabhrajj/smartsense/node1"  

const char *T_DATA   = TOPIC_PREFIX "/data";
const char *T_STATUS = TOPIC_PREFIX "/status";
const char *T_CMD    = TOPIC_PREFIX "/cmd";

// ---------- Data type ----------
struct Reading {
  uint32_t seq;
  uint32_t ts;       // seconds since boot
  float    temp;
  float    hum;
  uint8_t  motion;
  uint16_t light;
};

// ---------- Ring buffer ----------
Reading buf[BUF_SIZE];
int head = 0, tail = 0, count = 0;
uint32_t droppedCount = 0;
SemaphoreHandle_t bufMutex;

void bufPush(const Reading &r) {
  xSemaphoreTake(bufMutex, portMAX_DELAY);
  if (count == BUF_SIZE) {           // full: overwrite the oldest
    tail = (tail + 1) % BUF_SIZE;
    count--;
    droppedCount++;
  }
  buf[head] = r;
  head = (head + 1) % BUF_SIZE;
  count++;
  xSemaphoreGive(bufMutex);
}

// Look at the oldest reading without removing it
bool bufPeek(Reading &r) {
  bool ok = false;
  xSemaphoreTake(bufMutex, portMAX_DELAY);
  if (count > 0) {
    r = buf[tail];
    ok = true;
  }
  xSemaphoreGive(bufMutex);
  return ok;
}

// Remove the oldest reading (call after a successful publish)
void bufDrop() {
  xSemaphoreTake(bufMutex, portMAX_DELAY);
  if (count > 0) {
    tail = (tail + 1) % BUF_SIZE;
    count--;
  }
  xSemaphoreGive(bufMutex);
}

// ---------- PIR interrupt ----------
volatile bool motionLatched = false;
void IRAM_ATTR onMotion() { motionLatched = true; }

DHT dht(DHT_PIN, DHT22);
volatile uint32_t outageUntil = 0;
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);


// ---------- Sensor task ----------
void sensorTask(void *pv) {
  uint32_t seq = 0;
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      Reading r;
      r.seq    = seq++;
      r.ts     = millis() / 1000;
      r.temp   = t;
      r.hum    = h;
      r.motion = (motionLatched || digitalRead(PIR_PIN)) ? 1 : 0;
      r.light  = analogRead(LDR_PIN);
      motionLatched = false;
      digitalWrite(LED_PIN, r.motion);
      bufPush(r);
    }
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SAMPLE_MS));
  }
}

// ---------- MQTT command callback (just prints for now) ----------
void onCmd(char *topic, byte *payload, unsigned int len) {
  Serial.print("[CMD] ");
  Serial.write(payload, len);
  Serial.println();

  JsonDocument d;
  if (deserializeJson(d, payload, len) == DeserializationError::Ok) {
    if (d["outage"].is<int>()) {
      outageUntil = millis() + (uint32_t)d["outage"].as<int>() * 1000;
    }
  }
}

// ---------- Connection handling ----------
bool ensureConnected() {
  // simulated outage for testing
  if (millis() < outageUntil) {
    if (mqtt.connected()) {
      mqtt.disconnect();
      Serial.println("[TEST] simulated outage started");
    }
    return false;
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] connecting...");
    WiFi.begin(WIFI_SSID, WIFI_PASS, WIFI_CHANNEL);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) {
      vTaskDelay(pdMS_TO_TICKS(250));
    }
    if (WiFi.status() != WL_CONNECTED) return false;
    Serial.println("[WiFi] connected");
  }

  if (!mqtt.connected()) {
    char cid[40];
    snprintf(cid, sizeof(cid), "smartsense-%s-%04X", NODE_ID, (uint16_t)esp_random());
    // Last Will: broker publishes "offline" if we vanish without saying goodbye
    if (mqtt.connect(cid, NULL, NULL, T_STATUS, 1, true, "offline")) {
      mqtt.publish(T_STATUS, "online", true);
      mqtt.subscribe(T_CMD);
      Serial.println("[MQTT] connected");
    } else {
      Serial.printf("[MQTT] failed, rc=%d\n", mqtt.state());
      return false;
    }
  }
  return true;
}

// ---------- Network task ----------
void networkTask(void *pv) {
  for (;;) {
    if (!ensureConnected()) {
      vTaskDelay(pdMS_TO_TICKS(2000));   // readings stay safe in the ring buffer
      continue;
    }
    mqtt.loop();

    Reading r;
    while (bufPeek(r)) {
      JsonDocument doc;
      doc["id"]       = NODE_ID;
      doc["seq"]      = r.seq;
      doc["ts"]       = r.ts;
      doc["temp"]     = round(r.temp * 10) / 10.0;
      doc["hum"]      = round(r.hum * 10) / 10.0;
      doc["motion"]   = r.motion;
      doc["light"]    = r.light;
      // reading is "buffered" if it waited more than 3 s before being sent
      doc["buffered"] = ((millis() / 1000) - r.ts) > 3;

      char out[256];
      serializeJson(doc, out, sizeof(out));

      if (!mqtt.publish(T_DATA, out)) break;   // keep the reading, retry later
      bufDrop();                               // only remove after success
      Serial.println(out);
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  pinMode(PIR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  bufMutex = xSemaphoreCreateMutex();
  attachInterrupt(digitalPinToInterrupt(PIR_PIN), onMotion, RISING);

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onCmd);
  mqtt.setBufferSize(512);

  xTaskCreatePinnedToCore(sensorTask,  "sensor",  4096,  NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(networkTask, "network", 10240, NULL, 1, NULL, 1);
}

void loop() {
  vTaskDelete(NULL);
}

#include <Arduino.h>
#include <DHT.h>
#include <ArduinoJson.h>

#define DHT_PIN    15
#define PIR_PIN    13
#define LDR_PIN    34
#define LED_PIN    2
#define BUZZER_PIN 4

#define BUF_SIZE   64
#define SAMPLE_MS  2000
#define NODE_ID    "node1"

struct Reading {
  uint32_t seq;
  uint32_t ts;
  float    temp;
  float    hum;
  uint8_t  motion;
  uint16_t light;
};

Reading buf[BUF_SIZE];
int head = 0, tail = 0, count = 0;
uint32_t droppedCount = 0;
SemaphoreHandle_t bufMutex;

void bufPush(const Reading &r) {
  xSemaphoreTake(bufMutex, portMAX_DELAY);
  if (count == BUF_SIZE) {
    tail = (tail + 1) % BUF_SIZE;
    count--;
    droppedCount++;
  }
  buf[head] = r;
  head = (head + 1) % BUF_SIZE;
  count++;
  xSemaphoreGive(bufMutex);
}

bool bufPop(Reading &r) {
  bool ok = false;
  xSemaphoreTake(bufMutex, portMAX_DELAY);
  if (count > 0) {
    r = buf[tail];
    tail = (tail + 1) % BUF_SIZE;
    count--;
    ok = true;
  }
  xSemaphoreGive(bufMutex);
  return ok;
}

volatile bool motionLatched = false;
void IRAM_ATTR onMotion() { motionLatched = true; }

DHT dht(DHT_PIN, DHT22);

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

void networkTask(void *pv) {
  for (;;) {
    Reading r;
    while (bufPop(r)) {
      JsonDocument doc;
      doc["id"]       = NODE_ID;
      doc["seq"]      = r.seq;
      doc["ts"]       = r.ts;
      doc["temp"]     = round(r.temp * 10) / 10.0;
      doc["hum"]      = round(r.hum * 10) / 10.0;
      doc["motion"]   = r.motion;
      doc["light"]    = r.light;
      doc["buffered"] = false;
      serializeJson(doc, Serial);
      Serial.println();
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

  xTaskCreatePinnedToCore(sensorTask,  "sensor",  4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(networkTask, "network", 8192, NULL, 1, NULL, 1);
}

void loop() {
  vTaskDelete(NULL);
}

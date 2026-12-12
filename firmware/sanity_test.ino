#include <DHT.h>

#define DHT_PIN 15
#define PIR_PIN 13
#define LDR_PIN 34
#define LED_PIN 2
#define BUZZER_PIN 4

DHT dht(DHT_PIN, DHT22);

void setup() {
  Serial.begin(115200);
  dht.begin();
  pinMode(PIR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
}

void loop() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  int motion = digitalRead(PIR_PIN);
  int light = analogRead(LDR_PIN);

  Serial.printf("T=%.1fC H=%.1f%% Motion=%d Light=%d\n", t, h, motion, light);
  digitalWrite(LED_PIN, motion);
  delay(2000);
}

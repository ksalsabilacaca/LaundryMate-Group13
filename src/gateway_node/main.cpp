// firmware gateway node sebagai root mesh dan jembatan ke MQTT
// catatan penting: channel hotspot WiFi harus sama dgan channel mesh karna ESP32 cuma punya 1 radio
#include <Arduino.h>
#include <painlessMesh.h>
#include <PubSubClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>
#include "config.h"

Scheduler userScheduler;
painlessMesh mesh;
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

IPAddress myIP(0, 0, 0, 0);
uint32_t meshMsgCount = 0;

// terima status JSON dari mesin di mesh trus teruskan ke broker MQTT dgan flag retained
void receivedCallback(uint32_t from, String& msg) {
  meshMsgCount++;

  JsonDocument doc;
  if (deserializeJson(doc, msg)) return;
  if (strcmp(doc["type"] | "", "status") != 0) return;

  String topic = String(TOPIC_STATUS_PREFIX) + (doc["id"] | "unknown");
  Serial.printf("[MESH] terima status dari %u: %s\n", (unsigned)from, msg.c_str());

  if (!mqtt.connected()) {
    Serial.println("[MQTT] broker belum terhubung, status belum bisa dipublish");
    return;
  }

  if (mqtt.publish(topic.c_str(), msg.c_str(), true)) {
    Serial.printf("[MQTT] publish OK ke %s\n", topic.c_str());
  } else {
    Serial.printf("[MQTT] gagal publish ke %s\n", topic.c_str());
  }
}

void setup() {
  Serial.begin(115200);
}

void loop() {
  delay(100);
}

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

// ubah perintah dari topik laundry/cmd/<id> jadi broadcast JSON ke jaringan mesh
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String topicStr(topic);
  String payloadStr;
  for (unsigned int i = 0; i < length; i++) {
    payloadStr += (char)payload[i];
  }
  payloadStr.trim();
  if (payloadStr.length() == 0) {
    Serial.println("[MQTT->MESH] payload kosong, perintah diabaikan");
    return;
  }

  String target = topicStr.substring(topicStr.lastIndexOf('/') + 1);
  String cmd = payloadStr;
  String by = "";

  int sep = payloadStr.indexOf(':');
  if (sep > 0) {
    cmd = payloadStr.substring(0, sep);
    by  = payloadStr.substring(sep + 1);
  }

  JsonDocument doc;
  doc["type"]   = "cmd";
  doc["target"] = target;
  doc["cmd"]    = cmd;
  doc["by"]     = by;

  String out;
  serializeJson(doc, out);
  mesh.sendBroadcast(out);
  Serial.printf("[MQTT->MESH] %s\n", out.c_str());
}

// sambungkan ulang ke broker MQTT tiap 5 detik lengkap dgan LWT online dan offline
void reconnectMqtt() {
  static uint32_t lastTry = 0;
  if (millis() - lastTry < 5000) return;
  lastTry = millis();

  Serial.print("[MQTT] menyambung ke broker ");
  if (mqtt.connect(MQTT_CLIENT_ID, TOPIC_GATEWAY "/online", 1, true, "0")) {
    Serial.println("OK");
    bool pubOk = mqtt.publish(TOPIC_GATEWAY "/online", "1", true);
    bool subOk = mqtt.subscribe(TOPIC_CMD_SUB);
    Serial.printf("[MQTT] online=%d subscribe=%d\n", pubOk ? 1 : 0, subOk ? 1 : 0);
    // minta semua mesin kirim status terkini setelah gateway tersambung
    mesh.sendBroadcast("{\"type\":\"cmd\",\"target\":\"*\",\"cmd\":\"ping\"}");
  } else {
    Serial.printf("gagal rc=%d\n", mqtt.state());
  }
}

// kirim informasi jumlah node, memori heap, dan sinyal WiFi gateway ke broker
void publishGatewayStats() {
  JsonDocument doc;
  doc["nodes"]   = (uint32_t)mesh.getNodeList().size();
  doc["heap"]    = ESP.getFreeHeap();
  doc["minHeap"] = ESP.getMinFreeHeap();
  doc["msgs"]    = meshMsgCount;
  doc["up"]      = millis() / 1000;
  doc["rssi"]    = WiFi.RSSI();

  String out;
  serializeJson(doc, out);
  if (!mqtt.publish(TOPIC_GATEWAY "/stats", out.c_str())) {
    Serial.println("[MQTT] gagal publish statistik gateway");
  }
}

void setup() {
  Serial.begin(115200);

  mesh.setDebugMsgTypes(ERROR | STARTUP | CONNECTION);
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT, WIFI_AP_STA, MESH_CHANNEL);
  mesh.onReceive(&receivedCallback);
  mesh.stationManual(STATION_SSID, STATION_PASSWORD);
  mesh.setHostname(HOSTNAME);
  mesh.setRoot(true);
  mesh.setContainsRoot(true);

  mqtt.setServer(MQTT_BROKER_IP, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  mqtt.setBufferSize(512);
  // batasi timeout socket ke 3 detik biar gagal konek broker ga bikin mesh macet lama
  mqtt.setSocketTimeout(3);
}

void loop() {
  mesh.update();
  mqtt.loop();

  IPAddress ip = mesh.getStationIP();
  if (ip != myIP) {
    myIP = ip;
    if (myIP == IPAddress(0, 0, 0, 0)) {
      Serial.println("[WIFI] koneksi hotspot terputus, menunggu IP baru");
    } else {
      Serial.println("[WIFI] terhubung ke hotspot dgan IP: " + myIP.toString());
    }
  }

  if (myIP != IPAddress(0, 0, 0, 0) && !mqtt.connected()) {
    reconnectMqtt();
  }

  static uint32_t lastStats = 0;
  if (mqtt.connected() && millis() - lastStats > GATEWAY_STATS_MS) {
    lastStats = millis();
    publishGatewayStats();
  }
}

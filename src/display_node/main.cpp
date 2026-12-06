// firmware display node untuk OLED lorong, buzzer alarm, dan BLE booking
// format tulis ke characteristic BOOK dari HP pakai M1:nama, cancel:M1, atau reset:M1
#include <Arduino.h>
#include <painlessMesh.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <NimBLEDevice.h>
#include "config.h"

struct Slot {
  bool used;
  char id[8];
  char state[10];
  char rsv[16];
  uint32_t runSec;
  uint32_t lastSeen;
  uint32_t heap;
};

struct Command {
  char target[8];
  char cmd[10];
  char by[16];
};

// objek global mesh, OLED, sinkronisasi RTOS, dan BLE
Scheduler userScheduler;
painlessMesh mesh;
Adafruit_SSD1306 oled(128, 64, &Wire, -1);

Slot slots[MAX_MACHINES];
SemaphoreHandle_t tableMutex = nullptr;
QueueHandle_t alertQueue = nullptr;
QueueHandle_t cmdQueue = nullptr;

NimBLECharacteristic* statusChar = nullptr;
volatile bool bleConnected = false;
bool oledReady = false;

// satu fungsi penentu OFFLINE dipakai bersama oleh OLED dan BLE, termasuk batas timeout saat SLEEP
bool isSlotOffline(const Slot& s) {
  uint32_t age = millis() - s.lastSeen;
  if (strcmp(s.state, "SLEEP") == 0) {
    return age > SLEEP_OFFLINE_MS;
  }
  return age > OFFLINE_MS;
}

// cari slot mesin yg udah terdaftar atau buat slot kosong baru, dipanggil saat mutex dikunci
int findOrCreateSlot(const char* id) {
  for (int i = 0; i < MAX_MACHINES; i++) {
    if (slots[i].used && strcmp(slots[i].id, id) == 0) {
      return i;
    }
  }
  for (int i = 0; i < MAX_MACHINES; i++) {
    if (!slots[i].used) {
      memset(&slots[i], 0, sizeof(Slot));
      slots[i].used = true;
      strlcpy(slots[i].id, id, sizeof(slots[i].id));
      return i;
    }
  }
  return -1;
}

// terima status JSON dari node mesin lewat mesh trus simpan ke tabel
void receivedCallback(uint32_t from, String& msg) {
  JsonDocument doc;
  if (deserializeJson(doc, msg)) return;
  if (strcmp(doc["type"] | "", "status") != 0) return;

  const char* id    = doc["id"] | "?";
  const char* state = doc["state"] | "?";

  xSemaphoreTake(tableMutex, portMAX_DELAY);
  int idx = findOrCreateSlot(id);
  if (idx >= 0) {
    bool becameDone = (strcmp(state, "DONE") == 0 && strcmp(slots[idx].state, "DONE") != 0);
    strlcpy(slots[idx].state, state, sizeof(slots[idx].state));
    strlcpy(slots[idx].rsv, doc["rsv"] | "", sizeof(slots[idx].rsv));
    slots[idx].runSec   = doc["run"] | 0;
    slots[idx].heap     = doc["heap"] | 0;
    slots[idx].lastSeen = millis();

    if (becameDone && alertQueue != nullptr) {
      xQueueSend(alertQueue, &idx, 0);
    }
  }
  xSemaphoreGive(tableMutex);
}

// kirim perintah dari BLE ke seluruh mesh lewat loop biar aman
void sendCommand(const Command& c) {
  JsonDocument doc;
  doc["type"]   = "cmd";
  doc["target"] = c.target;
  doc["cmd"]    = c.cmd;
  doc["by"]     = c.by;

  String out;
  serializeJson(doc, out);
  mesh.sendBroadcast(out);
  Serial.println("[TX] " + out);
}

void setup() {
  Serial.begin(115200);
}

void loop() {
  delay(100);
}

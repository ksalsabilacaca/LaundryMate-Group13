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

void setup() {
  Serial.begin(115200);
}

void loop() {
  delay(100);
}

// firmware node mesin cuci untuk ESP32 yg ditempel di bodi mesin
// semua pemanggilan mesh cuma jalan dari loop biar aman, task lain titip data lewat queue
#include <Arduino.h>
#include <painlessMesh.h>
#include <ArduinoJson.h>
#include "esp_sleep.h"
#include "config.h"

// empat status utama mesin cuci
enum MachineState : uint8_t {
  ST_IDLE,
  ST_RESERVED,
  ST_RUNNING,
  ST_DONE
};

const char* stateName(MachineState s) {
  switch (s) {
    case ST_IDLE:     return "IDLE";
    case ST_RESERVED: return "RESERVED";
    case ST_RUNNING:  return "RUNNING";
    case ST_DONE:     return "DONE";
  }
  return "UNKNOWN";
}

// daftar jenis event yg dikirim ke task pengatur state lewat antrean event
enum EventType : uint8_t {
  EV_VIB_ON,
  EV_VIB_OFF,
  EV_DONE_TIMER,
  EV_RSV_TIMER,
  EV_BUTTON,
  EV_CMD_RESERVE,
  EV_CMD_CANCEL,
  EV_CMD_RESET
};

struct Event {
  EventType type;
  char by[16];
};

// semua data status mesin disimpan dalam satu struct yg dijaga mutex
struct MachineInfo {
  MachineState state;
  bool vibrating;
  char reservedBy[16];
  uint16_t vibLevel;
  uint32_t runStartMs;
  uint32_t lastActivityMs;
};

// objek global mesh dan sinkronisasi RTOS
Scheduler userScheduler;
painlessMesh mesh;

QueueHandle_t eventQueue = nullptr;
QueueHandle_t txQueue = nullptr;
SemaphoreHandle_t infoMutex = nullptr;
TimerHandle_t doneTimer = nullptr;
TimerHandle_t reserveTimer = nullptr;

MachineInfo info;

// counter pulsa getaran dari ISR dilindungi spinlock biar aman antar core
volatile uint32_t pulseCount = 0;
portMUX_TYPE pulseMux = portMUX_INITIALIZER_UNLOCKED;

// jumlah boot tetap tersimpan di memori RTC walaupun ESP32 masuk deep sleep
RTC_DATA_ATTR uint32_t bootCount = 0;
uint32_t awakeWindowMs = IDLE_SLEEP_MS;

void setup() {
  Serial.begin(115200);
}

void loop() {
  delay(100);
}

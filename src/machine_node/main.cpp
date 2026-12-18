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

// kirim event ke antrean dan kembalikan false kalau antrean sedang penuh
bool postEvent(EventType type, const char* by = nullptr) {
  if (eventQueue == nullptr) return false;
  Event ev;
  ev.type = type;
  ev.by[0] = '\0';
  if (by != nullptr) {
    strlcpy(ev.by, by, sizeof(ev.by));
  }
  if (xQueueSend(eventQueue, &ev, 0) != pdTRUE) {
    Serial.printf("[QUEUE] antrean event penuh, event=%u gagal masuk\n", (unsigned)type);
    return false;
  }
  return true;
}

// minta loop untuk segera broadcast status terbaru ke mesh
void requestPublish() {
  if (txQueue == nullptr) return;
  uint8_t flag = 1;
  xQueueSend(txQueue, &flag, 0);
}

// bersihkan nama pembooking saat mesin balik kosong atau mulai siklus baru
void resetReservation() {
  info.reservedBy[0] = '\0';
}

// ISR pin SW-420, cukup tambah counter secepat mungkin
void IRAM_ATTR onVibration() {
  portENTER_CRITICAL_ISR(&pulseMux);
  pulseCount++;
  portEXIT_CRITICAL_ISR(&pulseMux);
}

// callback software timer RTOS, cukup kirim event ke antrean
void doneTimerCb(TimerHandle_t) {
  postEvent(EV_DONE_TIMER);
}

void reserveTimerCb(TimerHandle_t) {
  postEvent(EV_RSV_TIMER);
}

// ubah kode bangun ESP32 jadi label singkat biar enak dibaca di serial monitor
const char* wakeCauseName(esp_sleep_wakeup_cause_t cause) {
  switch (cause) {
    case ESP_SLEEP_WAKEUP_EXT0:  return "GETARAN_EXT0";
    case ESP_SLEEP_WAKEUP_TIMER: return "TIMER_HEARTBEAT";
    default:                     return "POWER_ON";
  }
}

// task 1 di core 1 prioritas 3 untuk sampling pulsa SW-420 dan baca tombol
void sensorTask(void*) {
  uint8_t onStreak = 0;
  uint8_t offStreak = 0;
  bool reportedVibrating = false;
  bool lastBtn = HIGH;
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));

    uint32_t pulses = 0;
    portENTER_CRITICAL(&pulseMux);
    pulses = pulseCount;
    pulseCount = 0;
    portEXIT_CRITICAL(&pulseMux);

    bool active = (pulses >= VIB_PULSE_THRESHOLD);
    if (active) {
      if (onStreak < 255) onStreak++;
      offStreak = 0;
    } else {
      if (offStreak < 255) offStreak++;
      onStreak = 0;
    }

    // status lokal cuma berubah kalau event berhasil masuk antrean biar transisi ga hilang
    if (!reportedVibrating && onStreak >= VIB_ON_SAMPLES) {
      if (postEvent(EV_VIB_ON)) {
        reportedVibrating = true;
      }
    } else if (reportedVibrating && offStreak >= VIB_OFF_SAMPLES) {
      if (postEvent(EV_VIB_OFF)) {
        reportedVibrating = false;
      }
    }

    xSemaphoreTake(infoMutex, portMAX_DELAY);
    info.vibLevel = (uint16_t)pulses;
    if (pulses > 0) {
      info.lastActivityMs = millis();
    }
    xSemaphoreGive(infoMutex);

    // baca tombol aktif LOW dgan deteksi saat baru ditekan
    bool btnNow = digitalRead(PIN_BUTTON);
    if (lastBtn == HIGH && btnNow == LOW) {
      postEvent(EV_BUTTON);
    }
    lastBtn = btnNow;
  }
}

// task 2 di core 1 prioritas 2 sebagai satu satunya pemilik keputusan state mesin
void stateTask(void*) {
  Event ev;
  for (;;) {
    if (xQueueReceive(eventQueue, &ev, portMAX_DELAY) != pdTRUE) continue;

    xSemaphoreTake(infoMutex, portMAX_DELAY);
    MachineState oldState = info.state;
    info.lastActivityMs = millis();

    if (ev.type == EV_VIB_ON) info.vibrating = true;
    if (ev.type == EV_VIB_OFF) info.vibrating = false;

    switch (info.state) {
      case ST_IDLE:
        if (ev.type == EV_VIB_ON) {
          info.state = ST_RUNNING;
          info.runStartMs = millis();
        } else if (ev.type == EV_CMD_RESERVE) {
          info.state = ST_RESERVED;
          strlcpy(info.reservedBy, ev.by, sizeof(info.reservedBy));
          xTimerStart(reserveTimer, 0);
          Serial.printf("[TIMER] booking atas nama %s aktif %lu detik\n",
                        info.reservedBy, (unsigned long)(RESERVE_TIMEOUT_MS / 1000));
        }
        break;

      case ST_RESERVED:
        if (ev.type == EV_VIB_ON) {
          xTimerStop(reserveTimer, 0);
          info.state = ST_RUNNING;
          info.runStartMs = millis();
        } else if (ev.type == EV_CMD_CANCEL || ev.type == EV_RSV_TIMER || ev.type == EV_CMD_RESET) {
          xTimerStop(reserveTimer, 0);
          info.state = ST_IDLE;
          resetReservation();
        }
        break;

      case ST_RUNNING:
        if (ev.type == EV_VIB_OFF) {
          // mesin diam, mulai hitung mundur DONE biar ga ketipu jeda rendam atau bilas
          xTimerReset(doneTimer, 0);
          Serial.printf("[TIMER] getaran berhenti, hitung mundur %lu detik dimulai\n",
                        (unsigned long)(DONE_TIMEOUT_MS / 1000));
        } else if (ev.type == EV_VIB_ON) {
          // mesin bergetar lagi sebelum timer habis, batalkan hitung mundur
          xTimerStop(doneTimer, 0);
          Serial.println("[TIMER] getaran lanjut lagi, timer DONE dibatalkan");
        } else if (ev.type == EV_DONE_TIMER && !info.vibrating) {
          info.state = ST_DONE;
        } else if (ev.type == EV_CMD_RESET) {
          // pertahankan RUNNING selama sensor masih bergetar biar mesin aktif ga terlihat kosong
          if (info.vibrating) {
            Serial.println("[STATE] reset diabaikan karna mesin masih bergetar");
          } else {
            xTimerStop(doneTimer, 0);
            info.state = ST_IDLE;
            resetReservation();
          }
        }
        break;

      case ST_DONE:
        if (ev.type == EV_BUTTON || ev.type == EV_CMD_RESET) {
          if (info.vibrating) {
            info.state = ST_RUNNING;
            info.runStartMs = millis();
            resetReservation();
          } else {
            info.state = ST_IDLE;
            resetReservation();
          }
        } else if (ev.type == EV_VIB_ON) {
          info.state = ST_RUNNING;
          info.runStartMs = millis();
          resetReservation();
        }
        break;
    }

    bool changed = (oldState != info.state);
    MachineState nowState = info.state;
    xSemaphoreGive(infoMutex);

    if (changed) {
      Serial.printf("[STATE] %s -> %s\n", stateName(oldState), stateName(nowState));
      requestPublish();
    }
  }
}

// task 3 di core 1 prioritas 1 untuk menyalakan 3 LED sesuai state mesin
void ledTask(void*) {
  bool blink = false;
  for (;;) {
    xSemaphoreTake(infoMutex, portMAX_DELAY);
    MachineState s = info.state;
    xSemaphoreGive(infoMutex);

    blink = !blink;
    digitalWrite(PIN_LED_GREEN,  (s == ST_IDLE) ? HIGH : LOW);
    digitalWrite(PIN_LED_YELLOW, (s == ST_RUNNING || (s == ST_RESERVED && blink)) ? HIGH : LOW);
    digitalWrite(PIN_LED_RED,    (s == ST_DONE && blink) ? HIGH : LOW);
    vTaskDelay(pdMS_TO_TICKS(300));
  }
}

// susun status mesin ke format JSON trus kirim broadcast ke semua node mesh
void publishStatus(const char* overrideState = nullptr) {
  JsonDocument doc;

  xSemaphoreTake(infoMutex, portMAX_DELAY);
  doc["type"]  = "status";
  doc["id"]    = NODE_ID;
  doc["state"] = (overrideState != nullptr) ? overrideState : stateName(info.state);
  doc["vib"]   = info.vibLevel;
  doc["rsv"]   = info.reservedBy;
  doc["run"]   = (info.state == ST_RUNNING) ? (millis() - info.runStartMs) / 1000 : 0;
  xSemaphoreGive(infoMutex);

  doc["up"]   = millis() / 1000;
  doc["heap"] = ESP.getFreeHeap();

  String out;
  serializeJson(doc, out);
  mesh.sendBroadcast(out);
  Serial.println("[TX] " + out);
}

// terima perintah dari display atau gateway lewat jaringan mesh
void receivedCallback(uint32_t from, String& msg) {
  JsonDocument doc;
  if (deserializeJson(doc, msg)) return;

  const char* type   = doc["type"] | "";
  const char* target = doc["target"] | "";
  if (strcmp(type, "cmd") != 0) return;
  if (strcmp(target, NODE_ID) != 0 && strcmp(target, "*") != 0) return;

  const char* cmd = doc["cmd"] | "";
  Serial.printf("[RX] cmd=%s dari node %u\n", cmd, (unsigned)from);

  if (strcmp(cmd, "reserve") == 0) {
    postEvent(EV_CMD_RESERVE, doc["by"] | "anon");
  } else if (strcmp(cmd, "cancel") == 0) {
    postEvent(EV_CMD_CANCEL);
  } else if (strcmp(cmd, "reset") == 0) {
    postEvent(EV_CMD_RESET);
  } else if (strcmp(cmd, "ping") == 0) {
    requestPublish();
  }
}

void changedConnectionCallback() {
  Serial.printf("[MESH] jumlah node terhubung: %u\n", (unsigned)mesh.getNodeList().size());
  requestPublish();
}

// cek apakah kondisi aman buat tidur, batalkan kalau ada getaran atau perintah baru
void goToDeepSleep() {
  Serial.println("[PWR] mesin IDLE lama, menyiapkan mode deep sleep");
  publishStatus("SLEEP");

  uint32_t startWait = millis();
  while (millis() - startWait < 500) {
    mesh.update();
    if (uxQueueMessagesWaiting(eventQueue) > 0) {
      Serial.println("[PWR] deep sleep dibatalkan karna ada event baru masuk");
      requestPublish();
      return;
    }
    xSemaphoreTake(infoMutex, portMAX_DELAY);
    bool stillSafe = (info.state == ST_IDLE && !info.vibrating);
    xSemaphoreGive(infoMutex);
    if (!stillSafe) {
      Serial.println("[PWR] deep sleep dibatalkan karna status mesin berubah");
      requestPublish();
      return;
    }
  }
  mesh.stop();

  int wakeLevel = (VIB_IDLE_LEVEL == LOW) ? 1 : 0;
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_VIB, wakeLevel);
  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_TIMER_S * 1000000ULL);
  esp_deep_sleep_start();
}

void setup() {
  Serial.begin(115200);
  bootCount++;

  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  Serial.printf("\n[BOOT] %s boot ke-%u, wake=%s (%d)\n", NODE_ID, (unsigned)bootCount, wakeCauseName(cause), (int)cause);
  awakeWindowMs = (cause == ESP_SLEEP_WAKEUP_TIMER) ? 15000UL : IDLE_SLEEP_MS;

  pinMode(PIN_VIB, INPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);

  memset(&info, 0, sizeof(info));
  info.state = ST_IDLE;
  info.vibrating = false;
  info.lastActivityMs = millis();

  eventQueue   = xQueueCreate(16, sizeof(Event));
  txQueue      = xQueueCreate(8, sizeof(uint8_t));
  infoMutex    = xSemaphoreCreateMutex();
  doneTimer    = xTimerCreate("done", pdMS_TO_TICKS(DONE_TIMEOUT_MS), pdFALSE, nullptr, doneTimerCb);
  reserveTimer = xTimerCreate("rsv",  pdMS_TO_TICKS(RESERVE_TIMEOUT_MS), pdFALSE, nullptr, reserveTimerCb);

  if (!eventQueue || !txQueue || !infoMutex || !doneTimer || !reserveTimer) {
    Serial.println("[ERR] gagal buat handle RTOS, restart board atau cek RAM");
    return;
  }

  attachInterrupt(digitalPinToInterrupt(PIN_VIB), onVibration, CHANGE);

  mesh.setDebugMsgTypes(ERROR | STARTUP);
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT, WIFI_AP_STA, MESH_CHANNEL);
  mesh.setContainsRoot(true);
  mesh.onReceive(&receivedCallback);
  mesh.onChangedConnections(&changedConnectionCallback);

  // tiga task aplikasi dipasang di core 1 dgan prioritas berbeda
  xTaskCreatePinnedToCore(sensorTask, "sensor", 3072, nullptr, 3, nullptr, 1);
  xTaskCreatePinnedToCore(stateTask,  "state",  4096, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(ledTask,    "led",    2048, nullptr, 1, nullptr, 1);
}

void loop() {
  mesh.update();

  uint8_t req = 0;
  bool needSend = false;
  while (txQueue != nullptr && xQueueReceive(txQueue, &req, 0) == pdTRUE) {
    needSend = true;
  }

  static uint32_t lastBeat = 0;
  if (millis() - lastBeat > HEARTBEAT_MS) {
    lastBeat = millis();
    needSend = true;
  }

  if (needSend) {
    publishStatus();
  }

#if ENABLE_DEEP_SLEEP
  // deep sleep cuma jalan pas IDLE, tidak bergetar, dan tidak ada antrean event tertunda
  xSemaphoreTake(infoMutex, portMAX_DELAY);
  bool canSleep = (info.state == ST_IDLE && !info.vibrating);
  uint32_t quietFor = millis() - info.lastActivityMs;
  xSemaphoreGive(infoMutex);

  if (canSleep && uxQueueMessagesWaiting(eventQueue) == 0 && quietFor > awakeWindowMs) {
    goToDeepSleep();
  }
#endif
}

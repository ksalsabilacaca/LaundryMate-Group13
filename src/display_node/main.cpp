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

// pisahkan teks perintah BLE format M1:nama atau cancel:M1 jadi struct perintah
bool parseBleCommand(const String& rawText, Command& out) {
  String s = rawText;
  s.trim();
  int sep = s.indexOf(':');
  if (sep < 1 || sep >= (int)s.length() - 1) return false;

  String left  = s.substring(0, sep);
  String right = s.substring(sep + 1);
  left.trim();
  right.trim();
  if (left.length() == 0 || right.length() == 0) return false;

  memset(&out, 0, sizeof(out));
  if (left == "cancel" || left == "reset") {
    strlcpy(out.cmd, left.c_str(), sizeof(out.cmd));
    strlcpy(out.target, right.c_str(), sizeof(out.target));
  } else {
    strlcpy(out.cmd, "reserve", sizeof(out.cmd));
    strlcpy(out.target, left.c_str(), sizeof(out.target));
    strlcpy(out.by, right.c_str(), sizeof(out.by));
  }
  return true;
}

class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer*, NimBLEConnInfo&) override {
    bleConnected = true;
    Serial.println("[BLE] HP terhubung");
  }

  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
    bleConnected = false;
    Serial.println("[BLE] HP terputus, mulai advertising lagi");
    NimBLEDevice::startAdvertising();
  }
};

class BookCb : public NimBLECharacteristicCallbacks {
  // callback ini jalan di task BLE, jadi jangan panggil mesh langsung, titip ke antrean
  void onWrite(NimBLECharacteristic* ch, NimBLEConnInfo&) override {
    NimBLEAttValue val = ch->getValue();
    String text((const char*)val.data(), val.length());

    Command cmd;
    if (!parseBleCommand(text, cmd)) {
      Serial.println("[BLE] format salah, pakai M1:Nama, cancel:M1, atau reset:M1");
      return;
    }

    if (cmdQueue != nullptr && xQueueSend(cmdQueue, &cmd, 0) == pdTRUE) {
      Serial.printf("[BLE] perintah masuk antrean: %s %s %s\n", cmd.cmd, cmd.target, cmd.by);
    } else {
      Serial.println("[BLE] antrean perintah penuh, silakan kirim ulang");
    }
  }
};

// siapkan GATT server BLE dgan dua characteristic: STATUS dan BOOK
void setupBLE() {
  NimBLEDevice::init(BLE_NAME);
  NimBLEDevice::setMTU(185);

  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCb());

  NimBLEService* svc = server->createService(SERVICE_UUID);
  statusChar = svc->createCharacteristic(
      STATUS_CHAR_UUID,
      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);

  NimBLECharacteristic* bookChar = svc->createCharacteristic(
      BOOK_CHAR_UUID,
      NIMBLE_PROPERTY::WRITE);
  bookChar->setCallbacks(new BookCb());

  server->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setName(BLE_NAME);
  adv->addServiceUUID(SERVICE_UUID);
  adv->start();
}

// buat ringkasan status singkat untuk dikirim lewat BLE notify ke HP
String buildSummary() {
  String summary;
  xSemaphoreTake(tableMutex, portMAX_DELAY);
  for (int i = 0; i < MAX_MACHINES; i++) {
    if (!slots[i].used) continue;
    summary += slots[i].id;
    summary += ':';
    summary += isSlotOffline(slots[i]) ? "OFFLINE" : slots[i].state;
    if (slots[i].rsv[0] != '\0') {
      summary += '(';
      summary += slots[i].rsv;
      summary += ')';
    }
    summary += ';';
  }
  xSemaphoreGive(tableMutex);
  return summary;
}

// gambar bagian judul paling atas dan indikator koneksi BLE di OLED
void renderHeader() {
  oled.setTextWrap(false);
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.printf("LaundryMate  %s", bleConnected ? "[BLE]" : "");
  oled.drawLine(0, 10, 127, 10, SSD1306_WHITE);
}

// gambar satu baris status mesin supaya teks ga turun nimpa baris bawah
void renderMachineRow(const Slot& s, int row) {
  uint32_t age = millis() - s.lastSeen;

  oled.setCursor(0, 14 + row * 12);
  if (isSlotOffline(s)) {
    oled.printf("%-3s OFFLINE", s.id);
  } else if (strcmp(s.state, "RUNNING") == 0) {
    uint32_t sec = s.runSec + (age / 1000);
    oled.printf("%-3s JALAN %02u:%02u %s", s.id, (unsigned)(sec / 60), (unsigned)(sec % 60), s.rsv);
  } else if (strcmp(s.state, "DONE") == 0) {
    oled.printf("%-3s SELESAI! %s", s.id, s.rsv);
  } else if (strcmp(s.state, "RESERVED") == 0) {
    oled.printf("%-3s BOOK  %s", s.id, s.rsv);
  } else if (strcmp(s.state, "SLEEP") == 0) {
    oled.printf("%-3s KOSONG (zzz)", s.id);
  } else {
    oled.printf("%-3s KOSONG", s.id);
  }
}

// task OLED di core 1 sebagai satu satunya pemilik bus I2C layar
void displayTask(void*) {
  for (;;) {
    oled.clearDisplay();
    renderHeader();

    int row = 0;
    xSemaphoreTake(tableMutex, portMAX_DELAY);
    for (int i = 0; i < MAX_MACHINES; i++) {
      if (!slots[i].used) continue;
      renderMachineRow(slots[i], row);
      row++;
    }
    xSemaphoreGive(tableMutex);

    if (row == 0) {
      oled.setCursor(0, 28);
      oled.print("Menunggu mesin...");
    }

    oled.display();
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

// jeda sambil cek tombol ACK tiap 25 ms biar klik sebentar langsung mematikan alarm
bool waitWithAck(uint32_t totalMs) {
  uint32_t elapsed = 0;
  while (elapsed < totalMs) {
    if (digitalRead(PIN_ACK_BUTTON) == LOW) {
      Serial.println("[BUZZER] tombol ACK ditekan, alarm dimatikan");
      return true;
    }
    uint32_t step = (totalMs - elapsed > 25) ? 25 : (totalMs - elapsed);
    vTaskDelay(pdMS_TO_TICKS(step));
    elapsed += step;
  }
  return false;
}

// task buzzer bunyi maksimal 10 bip saat ada mesin selesai, langsung diam begitu ACK ditekan
void buzzerTask(void*) {
  int idx = 0;
  for (;;) {
    if (xQueueReceive(alertQueue, &idx, portMAX_DELAY) != pdTRUE) continue;

    for (int k = 0; k < 10; k++) {
      digitalWrite(PIN_BUZZER, BUZZER_ON_LEVEL);
      if (waitWithAck(150)) break;
      digitalWrite(PIN_BUZZER, BUZZER_OFF_LEVEL);
      if (waitWithAck(350)) break;
    }
    digitalWrite(PIN_BUZZER, BUZZER_OFF_LEVEL);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, BUZZER_OFF_LEVEL);
  pinMode(PIN_ACK_BUTTON, INPUT_PULLUP);

  Wire.begin(PIN_SDA, PIN_SCL);
  oledReady = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (oledReady) {
    oled.setTextWrap(false);
  } else {
    Serial.println("[OLED] gagal init, cek kabel SDA SCL atau alamat I2C");
  }

  memset(slots, 0, sizeof(slots));
  tableMutex = xSemaphoreCreateMutex();
  alertQueue = xQueueCreate(8, sizeof(int));
  cmdQueue   = xQueueCreate(8, sizeof(Command));

  if (!tableMutex || !alertQueue || !cmdQueue) {
    Serial.println("[ERR] gagal buat handle RTOS di display");
    return;
  }

  mesh.setDebugMsgTypes(ERROR | STARTUP);
  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT, WIFI_AP_STA, MESH_CHANNEL);
  mesh.setContainsRoot(true);
  mesh.onReceive(&receivedCallback);

  setupBLE();

  if (oledReady) {
    xTaskCreatePinnedToCore(displayTask, "oled", 4096, nullptr, 1, nullptr, 1);
  }
  xTaskCreatePinnedToCore(buzzerTask, "buzzer", 2048, nullptr, 2, nullptr, 1);
}

void loop() {
  mesh.update();

  Command cmd;
  while (cmdQueue != nullptr && xQueueReceive(cmdQueue, &cmd, 0) == pdTRUE) {
    sendCommand(cmd);
  }

  static uint32_t lastNotify = 0;
  if (millis() - lastNotify > BLE_NOTIFY_MS) {
    lastNotify = millis();
    String summary = buildSummary();
    if (statusChar != nullptr) {
      statusChar->setValue((const uint8_t*)summary.c_str(), summary.length());
      if (bleConnected) {
        statusChar->notify();
      }
    }
  }
}

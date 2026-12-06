// alat uji cepat komponen baru pakai 1 ESP32 sebelum merakit 4 board
// tahap awal ini mengecek alamat I2C OLED dan nyala bergantian 3 LED
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define PIN_SDA        21
#define PIN_SCL        22
#define OLED_ADDR      0x3C
#define PIN_LED_GREEN  18
#define PIN_LED_YELLOW 19
#define PIN_LED_RED    23

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool oledReady = false;

// cari perangkat I2C dan cek apakah alamat OLED target merespon di bus
bool scanI2C() {
  Serial.println("[CHECK] mulai scan bus I2C");
  bool targetFound = false;
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("[CHECK] perangkat I2C ditemukan di alamat 0x%02X\n", addr);
      if (addr == OLED_ADDR) targetFound = true;
      found++;
    }
  }
  if (found == 0) {
    Serial.println("[CHECK] belum ada perangkat I2C terdeteksi, cek kabel SDA SCL VCC GND");
  }
  return targetFound;
}

void testLedSequence() {
  int pins[3] = {PIN_LED_GREEN, PIN_LED_YELLOW, PIN_LED_RED};
  const char* names[3] = {"HIJAU", "KUNING", "MERAH"};
  for (int i = 0; i < 3; i++) {
    Serial.printf("[CHECK] nyalakan LED %s (GPIO %d)\n", names[i], pins[i]);
    digitalWrite(pins[i], HIGH);
    delay(350);
    digitalWrite(pins[i], LOW);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);

  Wire.begin(PIN_SDA, PIN_SCL);
  bool addrOk = scanI2C();

  if (addrOk && oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    oledReady = true;
    oled.setTextWrap(false);
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 0);
    oled.println("LaundryMate Check");
    oled.drawLine(0, 10, 127, 10, SSD1306_WHITE);
    oled.setCursor(0, 20);
    oled.printf("OLED 0x%02X: OK", OLED_ADDR);
    oled.setCursor(0, 34);
    oled.println("Tes LED berjalan");
    oled.display();
  } else {
    Serial.printf("[CHECK] OLED tidak merespon di 0x%02X, cek kabel atau ganti alamat\n", OLED_ADDR);
  }

  testLedSequence();
}

void loop() {
  delay(500);
}

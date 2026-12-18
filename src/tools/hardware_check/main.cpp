// alat uji cepat semua komponen baru pakai 1 ESP32
// mengecek OLED I2C, 3 LED, buzzer aktif, tombol push button, dan sensor getar SW-420
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define PIN_SDA             21
#define PIN_SCL             22
#define OLED_ADDR           0x3C
#define PIN_LED_GREEN       18
#define PIN_LED_YELLOW      19
#define PIN_LED_RED         23
#define PIN_BUZZER          25
#define PIN_BUTTON          4
#define PIN_VIB             27
#define VIB_PULSE_THRESHOLD 3

// tukar ke LOW dan HIGH kalau modul buzzer yg dibeli tipe aktif LOW
#define BUZZER_ON_LEVEL     HIGH
#define BUZZER_OFF_LEVEL    LOW

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
bool oledReady = false;

volatile uint32_t vibPulses = 0;
portMUX_TYPE vibLock = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR onVibCheck() {
  portENTER_CRITICAL_ISR(&vibLock);
  vibPulses++;
  portEXIT_CRITICAL_ISR(&vibLock);
}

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

void testLedAndBuzzer() {
  int pins[3] = {PIN_LED_GREEN, PIN_LED_YELLOW, PIN_LED_RED};
  const char* names[3] = {"HIJAU", "KUNING", "MERAH"};
  for (int i = 0; i < 3; i++) {
    Serial.printf("[CHECK] nyalakan LED %s (GPIO %d)\n", names[i], pins[i]);
    digitalWrite(pins[i], HIGH);
    delay(300);
    digitalWrite(pins[i], LOW);
  }
  Serial.println("[CHECK] tes bunyi buzzer aktif di GPIO 25");
  digitalWrite(PIN_BUZZER, BUZZER_ON_LEVEL);
  delay(200);
  digitalWrite(PIN_BUZZER, BUZZER_OFF_LEVEL);
}

// tampilkan bacaan sensor dan tombol secara konsisten dgan LED di OLED
void drawCheckScreen(int vibLevel, uint32_t pulses, bool vibActive, bool btnPressed) {
  if (!oledReady) return;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println("LaundryMate HW Check");
  oled.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  oled.setCursor(0, 16);
  oled.printf("SW-420 lvl : %d", vibLevel);
  oled.setCursor(0, 28);
  oled.printf("Pulsa/200ms: %u", (unsigned)pulses);
  oled.setCursor(0, 40);
  oled.printf("Tombol     : %s", btnPressed ? "TEKAN" : "LEPAS");
  oled.setCursor(0, 52);
  if (btnPressed) {
    oled.print("Status: BUZZER+MERAH");
  } else if (vibActive) {
    oled.print("Status: GETAR+KUNING");
  } else {
    oled.print("Status: DIAM+HIJAU");
  }
  oled.display();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_VIB, INPUT);
  digitalWrite(PIN_BUZZER, BUZZER_OFF_LEVEL);

  attachInterrupt(digitalPinToInterrupt(PIN_VIB), onVibCheck, CHANGE);

  Wire.begin(PIN_SDA, PIN_SCL);
  bool addrOk = scanI2C();

  if (addrOk && oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    oledReady = true;
    oled.setTextWrap(false);
    drawCheckScreen(digitalRead(PIN_VIB), 0, false, false);
  } else {
    Serial.printf("[CHECK] OLED tidak merespon di 0x%02X, cek kabel atau ganti alamat\n", OLED_ADDR);
  }

  testLedAndBuzzer();
  Serial.println("[CHECK] tekan tombol GPIO 4 untuk tes buzzer, getarkan SW-420 untuk tes pulsa");
}

void loop() {
  delay(200);

  uint32_t pulses = 0;
  portENTER_CRITICAL(&vibLock);
  pulses = vibPulses;
  vibPulses = 0;
  portEXIT_CRITICAL(&vibLock);

  int vibLevel    = digitalRead(PIN_VIB);
  bool btnPressed = (digitalRead(PIN_BUTTON) == LOW);
  bool vibActive  = (pulses >= VIB_PULSE_THRESHOLD);

  digitalWrite(PIN_BUZZER,     btnPressed ? BUZZER_ON_LEVEL : BUZZER_OFF_LEVEL);
  digitalWrite(PIN_LED_GREEN,  vibActive ? LOW : HIGH);
  digitalWrite(PIN_LED_YELLOW, vibActive ? HIGH : LOW);
  digitalWrite(PIN_LED_RED,    btnPressed ? HIGH : LOW);

  drawCheckScreen(vibLevel, pulses, vibActive, btnPressed);
  Serial.printf("[LIVE] sw420_lvl=%d pulsa=%u getar=%s tombol=%s\n",
                vibLevel, (unsigned)pulses,
                vibActive ? "YA" : "DIAM",
                btnPressed ? "DITEKAN" : "LEPAS");
}

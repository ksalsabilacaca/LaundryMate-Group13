// alat kalibrasi sensor getar SW-420 sebelum upload firmware mesin
// buka serial monitor 115200, catat level saat diam buat batas diam di config
// getarkan sensor pakai dinamo DC, lihat angka pulsa buat atur threshold getaran
#include <Arduino.h>

#define PIN_VIB   27
#define SAMPLE_MS 200

volatile uint32_t pulseTotal = 0;
portMUX_TYPE pulseLock = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR onVibPulse() {
  portENTER_CRITICAL_ISR(&pulseLock);
  pulseTotal++;
  portEXIT_CRITICAL_ISR(&pulseLock);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_VIB, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_VIB), onVibPulse, CHANGE);
  Serial.println("[CAL] kalibrasi SW-420 siap di GPIO 27");
  Serial.println("[CAL] putar trimpot biru pelan kalau sensor terlalu peka atau kurang peka");
}

void loop() {
  delay(SAMPLE_MS);

  uint32_t count = 0;
  portENTER_CRITICAL(&pulseLock);
  count = pulseTotal;
  pulseTotal = 0;
  portEXIT_CRITICAL(&pulseLock);

  int currentLevel = digitalRead(PIN_VIB);
  Serial.printf("level:%d pulsa:%u\n", currentLevel, (unsigned)count);
}

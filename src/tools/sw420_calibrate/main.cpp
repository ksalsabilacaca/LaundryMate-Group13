// alat kalibrasi sensor getar SW-420 sebelum upload firmware mesin
// buka serial monitor 115200 trus lihat level saat diam dan jumlah pulsa saat bergetar
#include <Arduino.h>

#define PIN_VIB 27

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
}

void loop() {
  delay(200);
}

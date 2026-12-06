// konfigurasi pin dan identitas untuk node mesin cuci
// satu ESP32 dipasang di tiap mesin cuci, env M1 atau M2 otomatis pilih ID unit
#pragma once
#include <Arduino.h>

// identitas mesin cuci otomatis mengikuti angka unit di platformio
#ifndef MACHINE_UNIT
#define MACHINE_UNIT 1
#endif

#if MACHINE_UNIT == 2
#define NODE_ID "M2"
#else
#define NODE_ID "M1"
#endif

// pengaturan jaringan mesh wajib sama persis di semua 4 ESP32
#define MESH_PREFIX   "LaundryMesh"
#define MESH_PASSWORD "laundry123"
#define MESH_PORT     5555
#define MESH_CHANNEL  6

// pemetaan pin GPIO untuk sensor getar, tombol ambil cucian, dan 3 LED indikator
#define PIN_VIB        27
#define PIN_BUTTON     4
#define PIN_LED_GREEN  18
#define PIN_LED_YELLOW 19
#define PIN_LED_RED    23

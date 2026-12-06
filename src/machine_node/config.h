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

// level pin DO SW-420 saat mesin diam, samakan dgan hasil kalibrasi
#define VIB_IDLE_LEVEL LOW

// parameter sampling dan debounce getaran biar ga salah baca saat cuma kesenggol
#define SAMPLE_PERIOD_MS    200
#define VIB_PULSE_THRESHOLD 3
#define VIB_ON_SAMPLES      10
#define VIB_OFF_SAMPLES     10

// durasi timer mode demo, total diam sampai DONE sekitar 17 detik (2 detik debounce + 15 detik timer)
#define DONE_TIMEOUT_MS    15000UL
#define RESERVE_TIMEOUT_MS 60000UL
#define HEARTBEAT_MS       5000UL

// pengaturan hemat daya, set 0 dulu pas debug awal biar board ga langsung tidur
#define ENABLE_DEEP_SLEEP 1
#define IDLE_SLEEP_MS     45000UL
#define SLEEP_TIMER_S     300

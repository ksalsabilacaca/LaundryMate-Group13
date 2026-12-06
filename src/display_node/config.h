// konfigurasi display node yg dipasang di lorong ruang cuci
#pragma once
#include <Arduino.h>

#define NODE_ID "DISPLAY"

// pengaturan jaringan mesh wajib sama persis di semua node
#define MESH_PREFIX   "LaundryMesh"
#define MESH_PASSWORD "laundry123"
#define MESH_PORT     5555
#define MESH_CHANNEL  6

// pin OLED I2C, buzzer aktif, dan tombol ACK matikan alarm
#define PIN_SDA          21
#define PIN_SCL          22
#define OLED_ADDR        0x3C
#define PIN_BUZZER       25
#define PIN_ACK_BUTTON   4

// ubah ke LOW dan HIGH kalau modul buzzer yg dibeli tipe aktif LOW
#define BUZZER_ON_LEVEL  HIGH
#define BUZZER_OFF_LEVEL LOW

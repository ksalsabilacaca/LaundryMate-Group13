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

// batas jumlah mesin di tabel dan batas waktu deteksi OFFLINE saat aktif atau tidur
#define MAX_MACHINES     4
#define OFFLINE_MS       20000UL
#define SLEEP_OFFLINE_MS 360000UL
#define BLE_NOTIFY_MS    2000UL

// identitas dan UUID BLE GATT untuk booking lewat aplikasi di HP
#define BLE_NAME         "LaundryMate"
#define SERVICE_UUID     "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define STATUS_CHAR_UUID "6e400003-b5a3-f393-e0a9-e50e24dcca9e"
#define BOOK_CHAR_UUID   "6e400002-b5a3-f393-e0a9-e50e24dcca9e"

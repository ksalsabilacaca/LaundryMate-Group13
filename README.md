# LaundryMate: Distributed Laundry Machine Monitoring System

Final Project IoT 2026 - Kelompok 13.

## Anggota Kelompok 13

| No | NPM | Nama |
| --- | --- | --- |
| 1 | `2406348156` | Salsabila Maharani Mumtaz |
| 2 | `2406348950` | Reyhan Batara |
| 3 | `2406345425` | Zulfahmi Fajri |
| 4 | `2406487020` | Gorga Friedrik Simatupang |

LaundryMate adalah sistem monitoring mesin cuci bersama untuk kos atau asrama berbasis ESP32 dan FreeRTOS, setiap mesin dipasangi ESP32 dan sensor getar SW-420 untuk mendeteksi status `IDLE`, `RESERVED`, `RUNNING`, dan `DONE`, status dikirim lewat `painlessMesh` menuju display OLED di lorong dan gateway MQTT, dari gateway data diteruskan ke Mosquitto dan Node-RED untuk tampilan statistik pemakaian serta notifikasi Telegram, pengguna juga dapat melakukan booking lewat BLE dari HP sementara mesin yang lama kosong otomatis masuk mode deep sleep.

---

## 1. Arsitektur Sistem

Sistem dibagi menjadi empat board ESP32 agar beban radio WiFi, mesh, dan BLE tetap ringan serta mudah diuji per bagian.

```mermaid
flowchart LR
  subgraph Mesh["painlessMesh (tanpa router)"]
    M1["Machine Node M1<br/>SW-420 + LED + tombol"]
    M2["Machine Node M2<br/>SW-420 + LED + tombol"]
    D["Display Node<br/>OLED + buzzer + BLE"]
    G["Gateway Node (root)<br/>mesh <-> MQTT"]
  end
  HP["HP (nRF Connect)"] -- BLE booking --> D
  M1 <--> D
  M2 <--> D
  M1 <--> G
  M2 <--> G
  G -- WiFi STA --> R["Hotspot / Router"]
  R --> B["Laptop: Mosquitto + Node-RED"]
  B --> T["Telegram Bot"]
```

| Node | Jumlah | Tugas Utama |
| --- | --- | --- |
| `machine_node` | 2 (`M1`, `M2`) | Deteksi getaran, jalankan state machine, kirim status ke mesh, terima perintah booking atau reset, dan masuk deep sleep saat idle |
| `display_node` | 1 | Tampilkan status seluruh mesin di OLED, bunyikan buzzer saat ada mesin selesai, dan layani booking via BLE |
| `gateway_node` | 1 | Berperan sebagai root mesh dan jembatan dua arah antara jaringan mesh dengan broker MQTT |

### State Machine Tiap Mesin

Setiap node mesin menerapkan state machine terpusat pada `stateTask` agar perubahan status selalu terurut dan bebas konflik antar task.

```mermaid
stateDiagram-v2
  [*] --> IDLE
  IDLE --> RESERVED: cmd reserve (BLE / Node-RED)
  RESERVED --> IDLE: cancel / reserveTimer habis
  RESERVED --> RUNNING: getaran terdeteksi
  IDLE --> RUNNING: getaran terdeteksi
  RUNNING --> RUNNING: diam sebentar -> doneTimer di-reset saat bergetar lagi
  RUNNING --> DONE: diam terus selama debounce + DONE_TIMEOUT_MS
  DONE --> IDLE: tombol ambil cucian / cmd reset saat diam
  DONE --> RUNNING: langsung dipakai lagi
  IDLE --> [*]: idle lama -> deep sleep (bangun saat bergetar)
```

Status `DONE` memakai software timer FreeRTOS karena mesin cuci sering berhenti sebentar saat fase rendam atau perpindahan bilas, setelah getaran berhenti stabil selama 2 detik (`VIB_OFF_SAMPLES`) hitung mundur `DONE_TIMEOUT_MS` selama 15 detik dimulai sehingga total jeda menjadi sekitar 17 detik, apabila getaran muncul lagi sebelum waktu habis maka timer langsung dibatalkan sehingga tidak menimbulkan notifikasi palsu.

### Alur Task FreeRTOS di Machine Node

```mermaid
flowchart LR
  ISR["ISR getaran"] -->|counter + spinlock| S["sensorTask (P3)"]
  S -->|eventQueue| ST["stateTask (P2)"]
  TM["software timers"] -->|eventQueue| ST
  MR["mesh onReceive"] -->|eventQueue| ST
  ST -->|txQueue| L["loop(): mesh.update + sendBroadcast"]
  ST -. infoMutex .- LED["ledTask (P1)"]
```

Seluruh pemanggilan `painlessMesh` hanya dijalankan di dalam Arduino `loop()` karena library tersebut tidak thread-safe, sedangkan tiga task aplikasi (`sensorTask`, `stateTask`, `ledTask`) dipasang pada Core 1 dengan prioritas berbeda dan berkomunikasi melalui queue serta mutex sementara task driver WiFi bawaan ESP-IDF berjalan terpisah dari task aplikasi.

---

## 2. Pemetaan ke Modul Praktikum

| Konsep Materi | Implementasi di LaundryMate |
| --- | --- |
| SMP / Multicore | Task aplikasi dipasang eksplisit ke Core 1 lewat `xTaskCreatePinnedToCore`, terpisah dari driver WiFi internal ESP-IDF |
| Task Management | Pembagian `sensorTask`, `stateTask`, `ledTask`, `displayTask`, dan `buzzerTask` dengan prioritas berbeda |
| Memory Management | Pemantauan `ESP.getFreeHeap()` dan `ESP.getMinFreeHeap()` ke broker MQTT serta alokasi stack per task |
| Queue | Komunikasi asinkron lewat `eventQueue`, `txQueue`, `alertQueue`, dan `cmdQueue` |
| Mutex dan Critical Section | Perlindungan data bersama dengan `infoMutex`, `tableMutex`, dan spinlock `portMUX_TYPE` untuk ISR |
| Software Timer | `doneTimer` dan `reserveTimer` menggunakan `xTimerCreate`, `xTimerStart`, `xTimerReset`, dan `xTimerStop` |
| Hardware Interrupt | ISR `CHANGE` pada pin GPIO 27 untuk menghitung pulsa sensor getar SW-420 |
| BLE | NimBLE GATT Server v2 dengan characteristic `STATUS` (read/notify) dan `BOOK` (write) |
| Power Management | Mode deep sleep dengan bangun lewat `ext0` di GPIO 27 dan timer wake heartbeat |
| MQTT dan IoT Platform | Jembatan Gateway, Mosquitto, Node-RED, pesan retained, LWT online/offline, statistik pemakaian, dan bot Telegram |
| Mesh Networking | Jaringan `painlessMesh` empat node dengan gateway sebagai root bridge |

---

## 3. Daftar Komponen (BOM)

| Komponen | Qty | Catatan |
| --- | --- | --- |
| ESP32 DevKit V1 (30/38 pin) | 4 | 2 machine node, 1 display node, 1 gateway node |
| OLED 0.96 inch SSD1306 I2C (4 pin) | 1 | Alamat I2C default `0x3C` (VCC, GND, SCL, SDA) |
| Sensor Getar SW-420 | 2 | Modul lengkap dengan potensiometer sensitivitas |
| Buzzer Aktif | 1 | Tipe aktif, level nyala bisa diatur lewat `BUZZER_ON_LEVEL` |
| LED 5mm (Hijau, Kuning, Merah) | 6 | 3 LED per machine node |
| Resistor 220 Ohm | 6 | Pembatas arus untuk 6 LED |
| Push Button 6x6mm | 3 | 2 tombol ambil cucian dan 1 tombol ACK buzzer |
| Breadboard 400/830 titik | 3 | 2 untuk machine node dan 1 untuk display node |
| Kabel Jumper M-M dan M-F | 2 set | Secukupnya untuk koneksi sensor, OLED, LED, dan tombol |
| Kabel USB Data | 4 | Minimal kabel data untuk upload, saat demo boleh pakai adaptor/powerbank |
| Simulator Getar Dinamo DC | 2 | 2 dinamo DC + holder baterai AA + saklar + beban eksentrik ringan di kotak miniatur |

---

## 4. Wiring dan Setup Software (PlatformIO)

Ringkasan pin tiap node disusun pada tabel berikut dan panduan rangkaian lebih rinci tersedia di `docs/wiring-guide.md`.

| Node | Pemetaan Pin Utama |
| --- | --- |
| `machine_node` (`M1`, `M2`) | SW-420 DO `GPIO 27`, Tombol `GPIO 4` ke GND, LED Hijau `GPIO 18`, Kuning `GPIO 19`, Merah `GPIO 23` (+220 Ohm) |
| `display_node` | OLED SDA `GPIO 21`, SCL `GPIO 22`, Buzzer Aktif `GPIO 25`, Tombol ACK `GPIO 4` ke GND |
| `gateway_node` | Tidak perlu komponen tambahan, cukup colok USB ke laptop |

Proyek ini disusun memakai PlatformIO dengan versi platform dan library terkunci di `platformio.ini` agar kompilasi di keempat laptop konsisten serta partisi `huge_app.csv` langsung aktif, cukup buka folder proyek di IDE yang memiliki ekstensi PlatformIO lalu jalankan perintah flash sesuai environment target.

```bash
# uji komponen baru pakai 1 ESP32
pio run -e hardware_check -t upload
pio device monitor

# kalibrasi sensor getar SW-420
pio run -e sw420_calibrate -t upload

# upload firmware tiap node
pio run -e machine_m1 -t upload
pio run -e machine_m2 -t upload
pio run -e display -t upload
pio run -e gateway -t upload
```

Pada sisi laptop, jalankan broker Mosquitto memakai file konfigurasi lokal yang sudah disiapkan sebelum membuka Node-RED dan mengimpor `nodered/flows.json`.

```bash
mosquitto -c docs/mosquitto.conf -v
```

---

## 5. Langkah Pengerjaan Bertahap

Setiap tahap sebaiknya diuji sampai berhasil sebelum pindah ke tahap berikutnya agar masalah kabel dan masalah kode mudah dipisahkan, panduan ceklis lengkap juga dicatat di `docs/test-checklist.md`.

### Langkah 1: Uji Komponen Awal dengan 1 ESP32
Flash environment `hardware_check` ke satu ESP32 lalu buka Serial Monitor `115200`, pastikan alamat OLED `0x3C` terdeteksi, tiga LED berkedip bergantian, tombol `GPIO 4` membunyikan buzzer saat ditekan lalu diam saat dilepas, dan getaran SW-420 memunculkan angka pulsa di layar OLED maupun Serial.

### Langkah 2: Kalibrasi Sensor Getar SW-420
Flash environment `sw420_calibrate` lalu tempel SW-420 pada kotak miniatur dengan dinamo DC, catat nilai `level` saat diam ke `VIB_IDLE_LEVEL` di `src/machine_node/config.h` dan atur `VIB_PULSE_THRESHOLD` di bawah angka pulsa saat dinamo menyala sambil memutar potensiometer biru jika perlu.

### Langkah 3: Uji Machine Node Standalone
Set sementara `ENABLE_DEEP_SLEEP 0` di `src/machine_node/config.h` lalu flash `machine_m1`, nyalakan dinamo 3 detik hingga status berubah `IDLE -> RUNNING`, matikan 5 detik lalu nyalakan lagi untuk memastikan `doneTimer` ter-reset, kemudian matikan total sekitar 17 detik (2 detik debounce diam dan 15 detik timer) sampai `DONE` lalu tekan tombol `GPIO 4` agar kembali `IDLE`.

### Langkah 4: Integrasi Mesh (M1 + M2 + Display)
Flash `machine_m2` ke board mesin kedua dan `display` ke board lorong, dalam sekitar 10 detik layar OLED akan menampilkan baris `M1` dan `M2`, uji getaran sampai `SELESAI!` agar buzzer berbunyi lalu tekan tombol ACK sekali untuk mematikan alarm, cabut M2 untuk memverifikasi status `OFFLINE` setelah 20 detik.

### Langkah 5: Pengujian Booking BLE dari HP
Buka aplikasi nRF Connect di HP lalu hubungkan ke perangkat `LaundryMate`, aktifkan notifikasi pada characteristic `...0003` (`STATUS`) untuk melihat ringkasan status tiap 2 detik, kemudian tulis teks UTF-8 `M1:Zulfahmi` pada characteristic `...0002` (`BOOK`) sehingga M1 masuk status `RESERVED`, tunggu 60 detik untuk menguji timer habis atau kirim `cancel:M1`.

### Langkah 6: Gateway Node dan Broker MQTT
Aktifkan hotspot HP dengan channel WiFi yang sama dengan `MESH_CHANNEL` di semua file `config.h`, sambungkan laptop ke hotspot tersebut lalu cek IP laptop dan isikan ke `MQTT_BROKER_IP`, `STATION_SSID`, dan `STATION_PASSWORD` di `src/gateway_node/config.h`, setelah flash `gateway` pastikan topik `laundry/status/M1`, `laundry/status/M2`, `laundry/gateway/online`, dan `laundry/gateway/stats` masuk ke broker Mosquitto.

### Langkah 7: Node-RED, Statistik Pemakaian, dan Telegram
Impor `nodered/flows.json` ke Node-RED lalu klik Deploy, buat bot Telegram lewat BotFather dan ambil `chat_id` dari endpoint `getUpdates` lalu masukkan ke environment variable `TG_TOKEN` dan `TG_CHAT_ID` atau langsung pada node `siapkan Telegram`, statistik status, pembooking, jumlah siklus, dan total menit pemakaian tiap mesin langsung tampil pada panel Debug Node-RED serta dapat dikendalikan lewat tombol inject.

### Langkah 8: Uji Power Management (Deep Sleep)
Kembalikan `ENABLE_DEEP_SLEEP 1` pada `src/machine_node/config.h` lalu upload ulang, diamkan mesin selama 45 detik hingga OLED menampilkan `KOSONG (zzz)` dan board masuk deep sleep, nyalakan dinamo DC untuk membangunkan board lewat `ext0` di GPIO 27 hingga bergabung kembali ke mesh dan masuk status `RUNNING`.

### Langkah 9: Pengujian Menyeluruh dan Dokumentasi
Jalankan sembilan skenario uji secara berurutan, dokumentasikan foto rangkaian miniatur mesin cuci, tangkapan layar Serial Monitor, OLED, nRF Connect, panel Debug Node-RED, serta notifikasi Telegram untuk laporan akhir dan presentasi.

---

## 6. Skenario Pengujian

| No | Skenario | Hasil yang Diharapkan |
| --- | --- | --- |
| 1 | Mesin digetarkan minimal 2 detik | `IDLE -> RUNNING` tampil di LED, OLED, MQTT, dan Node-RED |
| 2 | Getaran berhenti 5 detik lalu lanjut lagi | Tetap `RUNNING` karena `doneTimer` dibatalkan |
| 3 | Getaran berhenti sekitar 17 detik | Berubah ke `DONE`, buzzer bunyi, siklus bertambah satu, notifikasi Telegram terkirim |
| 4 | Tombol ACK ditekan sebentar saat alarm bunyi | Buzzer langsung diam dalam sekali tekan |
| 5 | Booking via BLE (`M1:Zulfahmi`) saat `IDLE` | Status `RESERVED`, nama tampil di OLED tanpa menimpa baris bawah |
| 6 | Booking tidak dipakai selama 60 detik | Kembali ke `IDLE` otomatis lewat `reserveTimer` |
| 7 | Perintah dari Node-RED dan uji `reset` saat motor aktif | Perintah sampai ke mesin lewat gateway, dan `reset` saat bergetar tidak mengubah status jadi `IDLE` |
| 8 | Satu machine node dicabut | OLED menampilkan `OFFLINE` setelah 20 detik sementara node lain normal |
| 9 | Gateway dicabut dan mesin idle 45 detik | LWT `laundry/gateway/online` jadi `0`, mesin masuk deep sleep lalu bangun saat bergetar |

---

## 7. Troubleshooting

| Gejala | Penyebab dan Solusi |
| --- | --- |
| Gateway dapat IP namun node lain tidak masuk mesh | Channel hotspot tidak sama dengan `MESH_CHANNEL`, samakan nilai channel di semua `config.h` |
| Upload gagal atau teks `Sketch too big` | Pastikan `board_build.partitions = huge_app.csv` aktif di `platformio.ini` |
| OLED tidak menyala | Cek hasil scan I2C dari `hardware_check`, jika muncul `0x3D` ubah `OLED_ADDR` di `config.h` |
| Buzzer bunyi terus saat tidak alarm | Modul buzzer bertipe aktif LOW, tukar `BUZZER_ON_LEVEL` menjadi `LOW` dan `BUZZER_OFF_LEVEL` menjadi `HIGH` |
| Status `RUNNING` dan `IDLE` kedip cepat | Threshold terlalu rendah, naikkan `VIB_PULSE_THRESHOLD` atau putar potensiometer SW-420 |
| Pesan booking BLE tidak direspons mesin | Mesin sedang masuk deep sleep, perpanjang `IDLE_SLEEP_MS` saat demo booking atau bangunkan mesin dulu |
| Upload putus di tengah jalan | Gunakan kabel USB data yang baik dan pastikan `upload_speed = 460800` |

---

## 8. Pembagian Peran Kelompok

| Anggota | Fokus Utama |
| --- | --- |
| Salsabila Maharani Mumtaz (`2406348156`) | Setup repo dan PlatformIO, firmware `display_node` (OLED, buzzer ACK responsif, NimBLE GATT) |
| Zulfahmi Fajri (`2406345425`) | Tool `sw420_calibrate` dan `hardware_check`, firmware `machine_node` (ISR, state machine, timer, deep sleep) |
| Reyhan Batara (`2406348950`) | Firmware `gateway_node` (root mesh, MQTT bridge, LWT, heap stats), `mosquitto.conf`, dan `nodered/flows.json` |
| Gorga Friedrik Simatupang (`2406487020`) | Dokumentasi `README.md`, `docs/wiring-guide.md`, `docs/test-checklist.md`, integrasi miniatur dan pengujian |

---

## 9. Struktur Repository

```text
LaundryMate-Group13/
├── platformio.ini
├── README.md
├── src/
│   ├── machine_node/
│   │   ├── config.h
│   │   └── main.cpp
│   ├── display_node/
│   │   ├── config.h
│   │   └── main.cpp
│   ├── gateway_node/
│   │   ├── config.h
│   │   └── main.cpp
│   └── tools/
│       ├── sw420_calibrate/
│       │   └── main.cpp
│       └── hardware_check/
│           └── main.cpp
├── docs/
│   ├── mosquitto.conf
│   ├── wiring-guide.md
│   └── test-checklist.md
└── nodered/
    └── flows.json
```

---

## 10. Protokol Pesan Mesh dan MQTT

Format pesan broadcast JSON di dalam jaringan `painlessMesh` memakai struktur berikut.

```json
{"type":"status","id":"M1","state":"RUNNING","vib":7,"rsv":"Zulfahmi","run":125,"up":340,"heap":182340}
{"type":"cmd","target":"M1","cmd":"reserve","by":"Zulfahmi"}
```

Daftar topik MQTT yang dipakai antara `gateway_node`, broker Mosquitto, dan Node-RED dirangkum pada tabel berikut.

| Topik MQTT | Arah | Format Isi |
| --- | --- | --- |
| `laundry/status/<id>` | Gateway ke Broker (retained) | Payload JSON status mesin di atas |
| `laundry/cmd/<id>` | Node-RED ke Gateway | `reserve:Nama`, `cancel`, `reset`, atau `ping` |
| `laundry/gateway/online` | Gateway (LWT) | `1` saat aktif, `0` saat terputus |
| `laundry/gateway/stats` | Gateway ke Broker | `{"nodes","heap","minHeap","msgs","up","rssi"}` |

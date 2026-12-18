# Lembar Cek Pengujian LaundryMate

Daftar uji ini disusun bertahap mulai dari pengujian komponen tunggal menggunakan satu ESP32 sampai integrasi penuh empat ESP32 agar sumber masalah cepat ditemukan.

## Tahap A: Uji Komponen Baru dengan 1 ESP32

Tahap ini bisa dijalankan langsung ketika semua komponen sensor dan aktuator sudah tersedia sementara board ESP32 lainnya belum digabungkan, setiap item ditandai lulus jika output Serial Monitor dan reaksi fisik komponen sesuai.

| No | Environment PIO | Langkah Uji | Indikator Lulus | Status |
| --- | --- | --- | --- | --- |
| A1 | `hardware_check` | Hubungkan OLED ke GPIO 21/22 lalu buka Serial Monitor | Alamat `0x3C` terdeteksi dan teks tampil tajam di OLED | [ ] |
| A2 | `hardware_check` | Amati nyala awal LED Hijau, Kuning, Merah | Ketiga LED menyala bergantian tanpa redup | [ ] |
| A3 | `hardware_check` | Tekan tombol pada GPIO 4 | Buzzer berbunyi saat ditekan, diam saat dilepas, OLED tampil `TEKAN` | [ ] |
| A4 | `sw420_calibrate` | Biarkan SW-420 diam lalu catat kolom `level` | Nilai `level` stabil `0` atau `1`, catat ke `VIB_IDLE_LEVEL` | [ ] |
| A5 | `sw420_calibrate` | Nyalakan dinamo DC di kotak miniatur mesin | Angka `pulsa` naik stabil di atas `VIB_PULSE_THRESHOLD` | [ ] |
| A6 | `machine_m1` | Set `ENABLE_DEEP_SLEEP 0`, nyalakan dinamo 3 detik lalu matikan sekitar 17 detik | Serial mencatat `IDLE -> RUNNING -> DONE` dan tombol mengembalikan ke `IDLE` | [ ] |
| A7 | `display` | Hubungkan HP lewat nRF Connect ke `LaundryMate` | HP bisa baca `STATUS` dan kirim `M1:Zulfahmi` ke `BOOK` | [ ] |
| A8 | `gateway` | Sambungkan ke hotspot channel 6 dan Mosquitto laptop | Gateway mendapat IP dan muncul di topik `laundry/gateway/online` | [ ] |

## Tahap B: Skenario Pengujian Integrasi 4 ESP32

Setelah empat ESP32 siap dan seluruh node berjalan bersamaan di channel mesh yang sama, jalankan sembilan skenario berikut sebagai bukti pengujian untuk laporan akhir dan demonstrasi.

| No | Skenario | Langkah Singkat | Hasil yang Diharapkan | Status |
| --- | --- | --- | --- | --- |
| 1 | Mesin mulai mencuci | Nyalakan dinamo M1 minimal 2 detik | Status `IDLE -> RUNNING` di LED, OLED, MQTT, dan Node-RED | [ ] |
| 2 | Jeda rendam atau bilas | Matikan dinamo 5 detik lalu nyalakan lagi | Status tetap `RUNNING` karena `doneTimer` dibatalkan | [ ] |
| 3 | Cucian selesai | Matikan dinamo sekitar 17 detik (2 detik debounce diam + 15 detik timer) | Status `DONE`, buzzer bunyi, siklus naik satu, dan satu notifikasi Telegram masuk | [ ] |
| 4 | Matikan alarm ACK | Tekan sebentar tombol ACK di display | Buzzer langsung diam dalam sekali tekan | [ ] |
| 5 | Booking via BLE | Kirim `M1:Zulfahmi` dari nRF Connect saat `IDLE` | Status jadi `RESERVED`, LED kuning kedip, OLED tampil `BOOK Zulfahmi` | [ ] |
| 6 | Booking kedaluwarsa | Biarkan `RESERVED` selama 60 detik tanpa mencuci | Kembali `IDLE` otomatis lewat `reserveTimer` | [ ] |
| 7 | Kontrol dan uji reset aktif | Klik inject `Booking M1` atau kirim `reset` saat dinamo nyala | Perintah sampai ke M1, dan `reset` saat dinamo aktif tidak mengubah status jadi `IDLE` | [ ] |
| 8 | Deteksi node offline | Cabut kabel USB M2 selama 20 detik | OLED menampilkan `M2 OFFLINE` sementara M1 tetap normal | [ ] |
| 9 | LWT dan Deep Sleep | Cabut gateway untuk cek LWT `0`, biarkan M1 diam 45 detik lalu getarkan | Topik `laundry/gateway/online` jadi `0`, M1 masuk `SLEEP` lalu bangun saat bergetar | [ ] |

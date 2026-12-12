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

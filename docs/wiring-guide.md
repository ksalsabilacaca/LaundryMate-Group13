# Panduan Wiring LaundryMate

Dokumen ini merangkum pemetaan pin untuk pengujian awal satu ESP32 dan perakitan breadboard setiap node agar kabel tidak tertukar saat dirangkai.

## 1. Tes Awal Komponen dengan 1 ESP32 (`hardware_check`)

Semua komponen baru bisa diuji lebih dulu di satu breadboard memakai satu ESP32 sebelum tiga ESP32 lainnya digabungkan, urutan pin dibuat sama dengan firmware utama agar tidak perlu banyak mencabut kabel nanti.

| Komponen | Pin Komponen | Pin ESP32 | Catatan |
| --- | --- | --- | --- |
| OLED SSD1306 I2C | VCC / GND / SDA / SCL | 3V3 / GND / GPIO 21 / GPIO 22 | Alamat default `0x3C` |
| Sensor Getar SW-420 | VCC / GND / DO | 3V3 / GND / GPIO 27 | Pin RTC untuk deep sleep |
| Buzzer Aktif | (+) / (-) | GPIO 25 / GND | Atur polaritas lewat `BUZZER_ON_LEVEL` |
| Push Button | Kaki 1 / Kaki 2 | GPIO 4 / GND | Mode internal `INPUT_PULLUP` |
| LED Hijau + 220 Ohm | Anoda / Katoda | GPIO 18 / GND | Indikator diam atau `IDLE` |
| LED Kuning + 220 Ohm | Anoda / Katoda | GPIO 19 / GND | Indikator getar atau `RUNNING` |
| LED Merah + 220 Ohm | Anoda / Katoda | GPIO 23 / GND | Indikator tombol atau `DONE` |

## 2. Breadboard Machine Node (`M1` dan `M2`)

Kedua node mesin memakai rangkaian yang persis sama sehingga breadboard `M1` dan `M2` bisa dirakit sekaligus sejak awal, perbedaan hanya pada environment PlatformIO `machine_m1` dan `machine_m2` saat proses flash.

| Komponen | Pin ESP32 | Fungsi |
| --- | --- | --- |
| SW-420 VCC / GND / DO | 3V3 / GND / GPIO 27 | Deteksi getaran dan bangun dari deep sleep |
| Push Button ambil cucian | GPIO 4 ke GND | Reset status `DONE` menjadi `IDLE` |
| LED Hijau (+ resistor 220 Ohm) | GPIO 18 | Menyala saat status `IDLE` |
| LED Kuning (+ resistor 220 Ohm) | GPIO 19 | Berkedip saat `RESERVED`, menyala saat `RUNNING` |
| LED Merah (+ resistor 220 Ohm) | GPIO 23 | Berkedip saat status `DONE` |

## 3. Breadboard Display Node (`display`)

Display node dipasang di lorong ruang cuci dengan satu layar OLED I2C, satu buzzer aktif, dan satu tombol ACK untuk mematikan alarm secara cepat.

| Komponen | Pin ESP32 | Fungsi |
| --- | --- | --- |
| OLED SSD1306 VCC / GND | 3V3 / GND | Catu daya layar I2C |
| OLED SSD1306 SDA / SCL | GPIO 21 / GPIO 22 | Jalur data dan clock I2C |
| Buzzer Aktif (+) / (-) | GPIO 25 / GND | Alarm bunyi saat ada mesin selesai |
| Push Button ACK | GPIO 4 ke GND | Mematikan alarm buzzer saat ditekan |

## 4. Gateway Node (`gateway`)

Gateway node tidak membutuhkan breadboard maupun komponen tambahan, cukup hubungkan langsung ke port USB laptop agar Serial Monitor bisa memantau alamat IP WiFi dan lalu lintas pesan MQTT.

## 5. Rangkaian Simulator Getar Dinamo DC dan Miniatur Mesin

Simulator getar dibuat terpisah dari daya ESP32 agar lonjakan arus motor DC tidak menyebabkan board restart, cukup sambungkan holder baterai AA secara seri dengan saklar dan dinamo DC lalu tempelkan beban ringan tidak simetris seperti potongan penghapus atau tutup botol kecil di poros dinamo supaya menghasilkan getaran stabil.

| Bagian Simulator | Bahan Sederhana | Cara Pasang |
| --- | --- | --- |
| Sumber getar | 2 dinamo DC + baterai AA + saklar | Tempelkan beban kecil miring di as poros dinamo |
| Bodi miniatur mesin | 2 kotak kardus tipis atau wadah plastik tipis | Tempel gambar pintu mesin cuci di sisi depan |
| Posisi dinamo DC | Dinding dalam kotak bagian samping | Rekatkan dengan double tape busa atau lem tembak |
| Posisi SW-420 | Dinding luar kotak sisi samping | Tempel rapat agar getaran terbaca jelas dan trimpot mudah diputar |

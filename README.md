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

// konfigurasi gateway node sebagai root mesh dan jembatan MQTT
#pragma once
#include <Arduino.h>
#include <IPAddress.h>

#define NODE_ID "GATEWAY"

// pengaturan mesh wajib sama dgan semua node dan channel hotspot di bawah
#define MESH_PREFIX   "LaundryMesh"
#define MESH_PASSWORD "laundry123"
#define MESH_PORT     5555
#define MESH_CHANNEL  6

// SSID dan password hotspot HP atau router yg dipakai laptop broker MQTT
#define STATION_SSID     "NamaHotspot"
#define STATION_PASSWORD "PasswordHotspot"
#define HOSTNAME         "laundry-gateway"

// alamat IP laptop tempat broker MQTT berjalan di port 1883
#define MQTT_BROKER_IP IPAddress(192, 168, 43, 10)
#define MQTT_PORT      1883
#define MQTT_CLIENT_ID "laundrymate-gateway"

// daftar topik MQTT untuk status mesin, perintah dua arah, dan statistik gateway
#define TOPIC_STATUS_PREFIX "laundry/status/"
#define TOPIC_CMD_SUB       "laundry/cmd/#"
#define TOPIC_GATEWAY       "laundry/gateway"

#define GATEWAY_STATS_MS 10000UL

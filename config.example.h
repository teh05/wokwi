#pragma once

// Copy this file to config.h and fill in your values.
// config.h is gitignored — do not commit your token.

// Wokwi IoT Gateway must reach this host (PC LAN IP, NOT localhost).
// Run: ipconfig  ->  IPv4 Address
#define MQTT_HOST "192.168.1.100"

#define MQTT_PORT 1883

// ThingsBoard device access token (Entities -> Devices -> tilapia-wokwi)
#define TB_ACCESS_TOKEN "PASTE_YOUR_DEVICE_ACCESS_TOKEN_HERE"

#pragma once

// Credenziali in secrets.h (escluso da git); qui i valori di default
#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef WIFI_SSID
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif

#ifndef MQTT_HOST
#define MQTT_HOST ""  // vuoto = MQTT disattivato
#endif
#ifndef MQTT_PORT
#define MQTT_PORT 1883
#endif
#ifndef MQTT_USER
#define MQTT_USER ""
#define MQTT_PASSWORD ""
#endif

#define AP_SSID "mauri32"
#define AP_PASSWORD "mauri32led"
#define HOSTNAME "mauri32"
#define TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"  // Italia, con ora legale

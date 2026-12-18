#pragma once

// Copia questo file in secrets.h e inserisci i tuoi dati.
// Senza WiFi (o se la connessione fallisce) il pannello crea
// la rete "mauri32" (password "mauri32led"), dashboard su http://192.168.4.1
#define WIFI_SSID "nome-rete"
#define WIFI_PASSWORD "password"

// Broker MQTT (Mosquitto su HAOS). Togli MQTT_HOST per disattivare Home Assistant.
#define MQTT_HOST "192.168.1.10"
#define MQTT_PORT 1883
#define MQTT_USER "mauri32"
#define MQTT_PASSWORD "password"

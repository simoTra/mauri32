#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32-VirtualMatrixPanel-I2S-DMA.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "effects.h"
#include "web_page.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif

#define AP_SSID "mauri32"
#define AP_PASSWORD "mauri32led"
#define HOSTNAME "mauri32"

// Pannelli 32x32, 1/8 scan ("four scan"), due in catena orizzontale
#define PANEL_RES_X 32
#define PANEL_RES_Y 32
#define NUM_ROWS 1
#define NUM_COLS 2
#define PANEL_CHAIN (NUM_ROWS * NUM_COLS)

// Pinout (pin 12 del connettore = GND su 1/8 scan, D non collegato)
#define R1_PIN 25
#define G1_PIN 26
#define B1_PIN 27
#define R2_PIN 14
#define G2_PIN 12
#define B2_PIN 13
#define A_PIN 23
#define B_PIN 19
#define C_PIN 5
#define D_PIN 17
#define E_PIN -1
#define LAT_PIN 4
#define OE_PIN 15
#define CLK_PIN 16

MatrixPanel_I2S_DMA *dma = nullptr;
VirtualMatrixPanel *display = nullptr;
WebServer server(80);
Preferences prefs;

struct Settings {
  int effect = 0;
  int brightness = 60;  // 0..255, bassa di default: meno corrente
  int speed = 50;       // 1..100, 50 = velocità normale
  uint32_t color = 0xFF7A2F;
} settings;

uint32_t settingsChangedAt = 0;  // 0 = niente da salvare

void loadSettings() {
  prefs.begin("mauri32", true);
  settings.effect = constrain(prefs.getInt("effect", settings.effect), 0, effects::count - 1);
  settings.brightness = prefs.getInt("bright", settings.brightness);
  settings.speed = prefs.getInt("speed", settings.speed);
  settings.color = prefs.getUInt("color", settings.color);
  prefs.end();
}

// Salva con ritardo: trascinare uno slider non deve scrivere in flash a ogni passo
void saveSettingsIfIdle() {
  if (!settingsChangedAt || millis() - settingsChangedAt < 3000) return;
  prefs.begin("mauri32", false);
  prefs.putInt("effect", settings.effect);
  prefs.putInt("bright", settings.brightness);
  prefs.putInt("speed", settings.speed);
  prefs.putUInt("color", settings.color);
  prefs.end();
  settingsChangedAt = 0;
}

void showText(const String &line1, const String &line2) {
  display->fillScreen(0);
  display->setTextColor(display->color565(255, 255, 255));
  display->setCursor(1, 4);
  display->print(line1);
  display->setCursor(1, 18);
  display->print(line2);
}

void startWifi() {
  WiFi.setHostname(HOSTNAME);
  if (strlen(WIFI_SSID) > 0) {
    showText("WiFi...", "");
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    for (int i = 0; i < 30 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  }

  IPAddress ip;
  if (WiFi.status() == WL_CONNECTED) {
    ip = WiFi.localIP();
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    ip = WiFi.softAPIP();
  }
  MDNS.begin(HOSTNAME);
  Serial.printf("Dashboard: http://%s  (http://%s.local)\n", ip.toString().c_str(), HOSTNAME);

  // L'IP non sta su una riga: prime due cifre sopra, ultime due sotto
  showText(String(ip[0]) + "." + ip[1] + ".", String(ip[2]) + "." + ip[3]);
  delay(4000);
}

void handleState() {
  String json = "{\"effect\":" + String(settings.effect) + ",\"brightness\":" + settings.brightness +
                ",\"speed\":" + settings.speed + ",\"color\":\"#";
  char hex[7];
  snprintf(hex, sizeof(hex), "%06X", settings.color);
  json += String(hex) + "\",\"effects\":[";
  for (int i = 0; i < effects::count; i++) {
    if (i) json += ",";
    json += "{\"id\":\"" + String(effects::list[i].id) + "\",\"name\":\"" + effects::list[i].name + "\"}";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handleSet() {
  if (server.hasArg("effect")) settings.effect = constrain(server.arg("effect").toInt(), 0, effects::count - 1);
  if (server.hasArg("brightness")) {
    settings.brightness = constrain(server.arg("brightness").toInt(), 0, 255);
    dma->setBrightness8(settings.brightness);
  }
  if (server.hasArg("speed")) settings.speed = constrain(server.arg("speed").toInt(), 1, 100);
  if (server.hasArg("color")) settings.color = strtoul(server.arg("color").c_str(), nullptr, 16) & 0xFFFFFF;
  settingsChangedAt = millis() | 1;
  server.send(200, "text/plain", "ok");
}

void setup() {
  Serial.begin(115200);
  loadSettings();

  HUB75_I2S_CFG::i2s_pins pins = {R1_PIN, G1_PIN, B1_PIN, R2_PIN, G2_PIN, B2_PIN,
                                  A_PIN, B_PIN, C_PIN, D_PIN, E_PIN,
                                  LAT_PIN, OE_PIN, CLK_PIN};

  // Un pannello four-scan si pilota come se fosse largo il doppio e alto la metà
  HUB75_I2S_CFG cfg(PANEL_RES_X * 2, PANEL_RES_Y / 2, PANEL_CHAIN, pins);
  cfg.clkphase = false;

  dma = new MatrixPanel_I2S_DMA(cfg);
  if (!dma->begin()) {
    Serial.println("Allocazione DMA fallita");
    while (true) delay(1000);
  }
  dma->setBrightness8(settings.brightness);
  dma->clearScreen();

  display = new VirtualMatrixPanel(*dma, NUM_ROWS, NUM_COLS, PANEL_RES_X, PANEL_RES_Y);
  display->setPhysicalPanelScanRate(FOUR_SCAN_32PX_HIGH);
  effects::begin(display);

  startWifi();

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/set", HTTP_POST, handleSet);
  server.begin();
}

void loop() {
  server.handleClient();
  saveSettingsIfIdle();

  static uint32_t lastFrame = millis();
  static float t = 0;
  uint32_t now = millis();
  if (now - lastFrame < 20) return;  // ~50 fps
  float dt = (now - lastFrame) / 1000.0f * settings.speed / 50.0f;
  lastFrame = now;
  t += dt;

  effects::render(settings.effect, t, dt, settings.color);
}

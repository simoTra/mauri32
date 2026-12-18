#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32-VirtualMatrixPanel-I2S-DMA.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>

#include "canvas.h"
#include "config.h"
#include "effects.h"
#include "ha.h"
#include "screens.h"
#include "settings.h"
#include "web_page.h"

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

// Luminosità minima per gli allarmi, anche se il pannello è basso o spento
#define ALERT_MIN_BRIGHTNESS 80

MatrixPanel_I2S_DMA *dma = nullptr;
VirtualMatrixPanel *display = nullptr;
WebServer server(80);

void show(const String &line1, const String &line2) {
  screens::drawText(line1, line2);
  canvas.flush(display);
}

void startWifi() {
  WiFi.setHostname(HOSTNAME);
  if (strlen(WIFI_SSID) > 0) {
    show("WiFi...", "");
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    for (int i = 0; i < 30 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  }

  IPAddress ip;
  if (WiFi.status() == WL_CONNECTED) {
    ip = WiFi.localIP();
    configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    ip = WiFi.softAPIP();
  }
  MDNS.begin(HOSTNAME);
  Serial.printf("Dashboard: http://%s  (http://%s.local)\n", ip.toString().c_str(), HOSTNAME);

  // L'IP non sta su una riga: prime due cifre sopra, ultime due sotto
  show(String(ip[0]) + "." + ip[1] + ".", String(ip[2]) + "." + ip[3]);
  delay(4000);
}

void handleState() {
  JsonDocument doc;
  doc["on"] = settings.on;
  doc["effect"] = settings.effect;
  doc["brightness"] = settings.brightness;
  doc["speed"] = settings.speed;
  char hex[8];
  snprintf(hex, sizeof(hex), "#%06X", settings.color);
  doc["color"] = hex;
  doc["mode"] = settings.mode;
  doc["rotation"] = settings.rotation;
  doc["mqtt"] = ha::connected();
  for (int i = 0; i < effects::count; i++) {
    doc["effects"][i]["id"] = effects::list[i].id;
    doc["effects"][i]["name"] = effects::list[i].name;
  }
  for (int i = 0; i < MODE_COUNT; i++) doc["modes"].add(modeNames[i]);
  String json;
  serializeJson(doc, json);
  server.send(200, "application/json", json);
}

void handleSet() {
  if (server.hasArg("on")) settings.on = server.arg("on") == "1";
  if (server.hasArg("effect")) settings.effect = constrain(server.arg("effect").toInt(), 0, effects::count - 1);
  if (server.hasArg("brightness")) settings.brightness = constrain(server.arg("brightness").toInt(), 0, 255);
  if (server.hasArg("speed")) settings.speed = constrain(server.arg("speed").toInt(), 1, 100);
  if (server.hasArg("color")) settings.color = strtoul(server.arg("color").c_str(), nullptr, 16) & 0xFFFFFF;
  if (server.hasArg("mode")) settings.mode = constrain(server.arg("mode").toInt(), 0, MODE_COUNT - 1);
  if (server.hasArg("rotation")) settings.rotation = constrain(server.arg("rotation").toInt(), 5, 120);
  settingsChanged();
  server.send(200, "text/plain", "ok");
}

// Schermata da mostrare: in rotazione cicla Orologio → Calendario → Effetto,
// saltando il calendario se non ci sono eventi
int currentScreen() {
  static int screen = MODE_CLOCK;
  static uint32_t since = 0;
  if (settings.mode != MODE_ROTATION) return settings.mode;
  if (millis() - since >= settings.rotation * 1000UL) {
    since = millis();
    do screen = screen == MODE_EFFECT ? MODE_CLOCK : screen + 1;
    while (screen == MODE_CALENDAR && !screens::hasCalendar());
  }
  return screen;
}

void setup() {
  Serial.begin(115200);
  settingsLoad();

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
  dma->setBrightness8(max(settings.brightness, 40));
  dma->clearScreen();

  display = new VirtualMatrixPanel(*dma, NUM_ROWS, NUM_COLS, PANEL_RES_X, PANEL_RES_Y);
  display->setPhysicalPanelScanRate(FOUR_SCAN_32PX_HIGH);
  canvas.cp437(true);
  canvas.setTextWrap(false);
  effects::begin();

  startWifi();
  ha::begin();

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/set", HTTP_POST, handleSet);
  server.begin();
}

void loop() {
  server.handleClient();
  ha::loop();
  settingsLoop();

  static uint32_t lastFrame = millis();
  static float t = 0;
  uint32_t now = millis();
  if (now - lastFrame < 20) return;  // ~50 fps
  float dt = (now - lastFrame) / 1000.0f * settings.speed / 50.0f;
  lastFrame = now;
  t += dt;

  bool alert = screens::alertActive();
  int brightness = alert ? max(settings.brightness, ALERT_MIN_BRIGHTNESS) : settings.brightness;
  static int appliedBrightness = -1;
  if (brightness != appliedBrightness) dma->setBrightness8(appliedBrightness = brightness);

  if (alert) {
    screens::drawAlert();
  } else if (!settings.on) {
    canvas.clear();
  } else {
    switch (currentScreen()) {
      case MODE_CLOCK: screens::drawClock(); break;
      case MODE_CALENDAR: screens::drawCalendar(); break;
      default: effects::render(settings.effect, t, dt, settings.color); break;
    }
  }
  canvas.flush(display);
}

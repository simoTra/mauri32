#include "ha.h"

#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include "config.h"
#include "effects.h"
#include "screens.h"
#include "settings.h"

#define T(x) "mauri32/" x

namespace ha {

static WiFiClient net;
static PubSubClient mqtt(net);
static bool enabled = false;
static bool statePending = true;
static uint32_t lastAttempt = 0;

static void publishJson(const char *topic, JsonDocument &doc, bool retain) {
  String out;
  serializeJson(doc, out);
  mqtt.publish(topic, out.c_str(), retain);
}

static void addCommon(JsonDocument &doc, const char *name, const char *id) {
  doc["name"] = name;
  doc["unique_id"] = String("mauri32_") + id;
  doc["availability_topic"] = T("status");
  JsonObject dev = doc["device"].to<JsonObject>();
  dev["identifiers"].add("mauri32");
  dev["name"] = "mauri32";
  dev["manufacturer"] = "DIY";
  dev["model"] = "Pannello LED HUB75 64x32";
  dev["configuration_url"] = "http://" + WiFi.localIP().toString();
}

static void publishDiscovery() {
  {
    JsonDocument doc;
    addCommon(doc, "Pannello", "light");
    doc["schema"] = "json";
    doc["command_topic"] = T("light/set");
    doc["state_topic"] = T("light/state");
    doc["brightness"] = true;
    doc["brightness_scale"] = 255;
    doc["supported_color_modes"].add("rgb");
    doc["effect"] = true;
    for (int i = 0; i < effects::count; i++) doc["effect_list"].add(effects::list[i].name);
    publishJson("homeassistant/light/mauri32/light/config", doc, true);
  }
  {
    JsonDocument doc;
    addCommon(doc, "Modalità", "mode");
    doc["command_topic"] = T("mode/set");
    doc["state_topic"] = T("mode/state");
    doc["icon"] = "mdi:view-carousel";
    for (int i = 0; i < MODE_COUNT; i++) doc["options"].add(modeNames[i]);
    publishJson("homeassistant/select/mauri32/mode/config", doc, true);
  }
  {
    JsonDocument doc;
    addCommon(doc, "Durata schermata", "rotation");
    doc["command_topic"] = T("rotation/set");
    doc["state_topic"] = T("rotation/state");
    doc["min"] = 5;
    doc["max"] = 120;
    doc["unit_of_measurement"] = "s";
    doc["entity_category"] = "config";
    doc["icon"] = "mdi:timer-outline";
    publishJson("homeassistant/number/mauri32/rotation/config", doc, true);
  }
  {
    JsonDocument doc;
    addCommon(doc, "Velocità effetti", "speed");
    doc["command_topic"] = T("speed/set");
    doc["state_topic"] = T("speed/state");
    doc["min"] = 1;
    doc["max"] = 100;
    doc["entity_category"] = "config";
    doc["icon"] = "mdi:speedometer";
    publishJson("homeassistant/number/mauri32/speed/config", doc, true);
  }
}

static void publishState() {
  JsonDocument doc;
  doc["state"] = settings.on ? "ON" : "OFF";
  doc["brightness"] = settings.brightness;
  doc["effect"] = effects::list[settings.effect].name;
  doc["color_mode"] = "rgb";
  doc["color"]["r"] = (settings.color >> 16) & 0xFF;
  doc["color"]["g"] = (settings.color >> 8) & 0xFF;
  doc["color"]["b"] = settings.color & 0xFF;
  publishJson(T("light/state"), doc, true);
  mqtt.publish(T("mode/state"), modeNames[settings.mode], true);
  mqtt.publish(T("rotation/state"), String(settings.rotation).c_str(), true);
  mqtt.publish(T("speed/state"), String(settings.speed).c_str(), true);
}

static void handleLight(const char *payload) {
  JsonDocument doc;
  if (deserializeJson(doc, payload)) return;
  if (doc["state"].is<const char *>()) settings.on = strcmp(doc["state"], "ON") == 0;
  if (doc["brightness"].is<int>()) settings.brightness = constrain(doc["brightness"].as<int>(), 0, 255);
  if (doc["effect"].is<const char *>())
    for (int i = 0; i < effects::count; i++)
      if (strcmp(doc["effect"], effects::list[i].name) == 0) settings.effect = i;
  if (doc["color"].is<JsonObject>()) {
    // Scegliere un colore da HA passa all'effetto "Colore fisso"
    settings.color = (doc["color"]["r"].as<uint32_t>() << 16) | (doc["color"]["g"].as<uint32_t>() << 8) |
                     doc["color"]["b"].as<uint32_t>();
    settings.effect = effects::count - 1;
  }
}

static void onMessage(char *topicRaw, byte *data, unsigned int len) {
  String topic(topicRaw);
  String payload;
  payload.concat((const char *)data, len);

  if (topic == T("data/info")) return screens::setInfo(payload.c_str());
  if (topic == T("data/calendar")) return screens::setCalendar(payload.c_str());
  if (topic == T("alert")) return screens::setAlert(payload.c_str());
  if (topic == "homeassistant/status") {
    // HA riavviato: rimanda discovery e stato
    if (payload == "online") publishDiscovery(), statePending = true;
    return;
  }

  if (topic == T("light/set")) {
    handleLight(payload.c_str());
  } else if (topic == T("mode/set")) {
    for (int i = 0; i < MODE_COUNT; i++)
      if (payload == modeNames[i]) settings.mode = i;
  } else if (topic == T("rotation/set")) {
    settings.rotation = constrain(int(payload.toFloat()), 5, 120);
  } else if (topic == T("speed/set")) {
    settings.speed = constrain(int(payload.toFloat()), 1, 100);
  } else {
    return;
  }
  settingsChanged();
}

void begin() {
  if (!strlen(MQTT_HOST)) return;
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(2048);  // la discovery della luce supera i 256 byte di default
  mqtt.setSocketTimeout(2);
  mqtt.setCallback(onMessage);
  enabled = true;
}

void loop() {
  if (!enabled || WiFi.status() != WL_CONNECTED) return;
  if (!mqtt.connected()) {
    if (lastAttempt && millis() - lastAttempt < 5000) return;
    lastAttempt = millis();
    if (!mqtt.connect("mauri32", MQTT_USER, MQTT_PASSWORD, T("status"), 0, true, "offline")) {
      Serial.printf("MQTT: connessione fallita (stato %d)\n", mqtt.state());
      return;
    }
    Serial.println("MQTT: connesso");
    mqtt.publish(T("status"), "online", true);
    publishDiscovery();
    mqtt.subscribe(T("+/set"));
    mqtt.subscribe(T("data/#"));
    mqtt.subscribe(T("alert"));
    mqtt.subscribe("homeassistant/status");
    statePending = true;
  }
  mqtt.loop();
  if (statePending) {
    publishState();
    statePending = false;
  }
}

void stateChanged() { statePending = true; }

bool connected() { return mqtt.connected(); }

}  // namespace ha

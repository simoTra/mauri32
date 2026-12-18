#include "settings.h"

#include <Arduino.h>
#include <Preferences.h>

#include "effects.h"
#include "ha.h"

const char *const modeNames[MODE_COUNT] = {"Rotazione", "Orologio", "Calendario", "Effetto"};

Settings settings;

static Preferences prefs;
static uint32_t changedAt = 0;  // 0 = niente da salvare

void settingsLoad() {
  prefs.begin("mauri32", true);
  settings.on = prefs.getBool("on", settings.on);
  settings.effect = constrain(prefs.getInt("effect", settings.effect), 0, effects::count - 1);
  settings.brightness = prefs.getInt("bright", settings.brightness);
  settings.speed = prefs.getInt("speed", settings.speed);
  settings.color = prefs.getUInt("color", settings.color);
  settings.mode = constrain(prefs.getInt("mode", settings.mode), 0, MODE_COUNT - 1);
  settings.rotation = prefs.getInt("rotation", settings.rotation);
  prefs.end();
}

void settingsChanged() {
  changedAt = millis() | 1;
  ha::stateChanged();
}

// Salva con ritardo: trascinare uno slider non deve scrivere in flash a ogni passo
void settingsLoop() {
  if (!changedAt || millis() - changedAt < 3000) return;
  prefs.begin("mauri32", false);
  prefs.putBool("on", settings.on);
  prefs.putInt("effect", settings.effect);
  prefs.putInt("bright", settings.brightness);
  prefs.putInt("speed", settings.speed);
  prefs.putUInt("color", settings.color);
  prefs.putInt("mode", settings.mode);
  prefs.putInt("rotation", settings.rotation);
  prefs.end();
  changedAt = 0;
}

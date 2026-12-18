#pragma once
#include <stdint.h>

enum Mode { MODE_ROTATION, MODE_CLOCK, MODE_CALENDAR, MODE_EFFECT, MODE_COUNT };
extern const char *const modeNames[MODE_COUNT];

struct Settings {
  bool on = true;
  int effect = 0;
  int brightness = 60;  // 0..255, bassa di default: meno corrente
  int speed = 50;       // 1..100, 50 = velocità normale
  uint32_t color = 0xFF7A2F;
  int mode = MODE_ROTATION;
  int rotation = 15;  // secondi per schermata
};

extern Settings settings;

void settingsLoad();
// Da chiamare dopo ogni modifica: salva in flash (con ritardo) e aggiorna HA
void settingsChanged();
void settingsLoop();

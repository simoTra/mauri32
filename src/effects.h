#pragma once
#include <stdint.h>

namespace effects {

struct Info {
  const char *id;
  const char *name;
};

extern const Info list[];
extern const int count;

void begin();

// Disegna un frame sul canvas. t e dt sono già scalati per la velocità;
// color è 0xRRGGBB (per "Colore fisso")
void render(int effect, float t, float dt, uint32_t color);

}  // namespace effects

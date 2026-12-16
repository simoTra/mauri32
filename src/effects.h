#pragma once
#include <stdint.h>

class VirtualMatrixPanel;

namespace effects {

constexpr int W = 64;
constexpr int H = 32;

struct Info {
  const char *id;
  const char *name;
};

extern const Info list[];
extern const int count;

void begin(VirtualMatrixPanel *display);

// t e dt sono già scalati per la velocità; color è 0xRRGGBB (per "Colore fisso")
void render(int effect, float t, float dt, uint32_t color);

}  // namespace effects

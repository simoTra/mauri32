#pragma once
#include <Adafruit_GFX.h>

class VirtualMatrixPanel;

constexpr int SCREEN_W = 64;
constexpr int SCREEN_H = 32;

// Frame buffer RGB888 con le primitive di Adafruit GFX (testo, forme).
// Si disegna tutto qui e poi un solo flush() evita lo sfarfallio.
class Canvas : public Adafruit_GFX {
 public:
  Canvas() : Adafruit_GFX(SCREEN_W, SCREEN_H) {}

  void drawPixel(int16_t x, int16_t y, uint16_t c) override {
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) return;
    px(x, y, (c >> 8) & 0xF8, (c >> 3) & 0xFC, (c << 3) & 0xF8);
  }

  inline void px(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    fb[y][x][0] = r;
    fb[y][x][1] = g;
    fb[y][x][2] = b;
  }

  void clear() { memset(fb, 0, sizeof(fb)); }
  void flush(VirtualMatrixPanel *display);

  static uint16_t color(uint32_t rgb) {
    return ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
  }

 private:
  uint8_t fb[SCREEN_H][SCREEN_W][3];
};

extern Canvas canvas;

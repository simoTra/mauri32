#include "canvas.h"

#include <ESP32-VirtualMatrixPanel-I2S-DMA.h>

Canvas canvas;

void Canvas::flush(VirtualMatrixPanel *display) {
  for (int y = 0; y < SCREEN_H; y++)
    for (int x = 0; x < SCREEN_W; x++) display->drawPixelRGB888(x, y, fb[y][x][0], fb[y][x][1], fb[y][x][2]);
}

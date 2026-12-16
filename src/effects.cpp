#include "effects.h"

#include <Arduino.h>
#include <ESP32-VirtualMatrixPanel-I2S-DMA.h>

namespace effects {

const Info list[] = {
    {"lava", "Lava lamp"},     {"plasma", "Plasma"}, {"fire", "Fuoco"},
    {"matrix", "Matrix"},      {"rainbow", "Arcobaleno"}, {"stars", "Stelle"},
    {"life", "Game of Life"},  {"solid", "Colore fisso"},
};
const int count = sizeof(list) / sizeof(list[0]);

static VirtualMatrixPanel *d = nullptr;

// Frame buffer: ogni effetto disegna qui, poi un solo flush evita lo sfarfallio
static uint8_t fb[H][W][3];

static inline void px(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
  fb[y][x][0] = r;
  fb[y][x][1] = g;
  fb[y][x][2] = b;
}

static void flush() {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) d->drawPixelRGB888(x, y, fb[y][x][0], fb[y][x][1], fb[y][x][2]);
}

static void hsv(float h, float s, float v, uint8_t &r, uint8_t &g, uint8_t &b) {
  h -= floorf(h);
  float i = floorf(h * 6), f = h * 6 - i;
  float p = v * (1 - s), q = v * (1 - f * s), u = v * (1 - (1 - f) * s);
  float rr, gg, bb;
  switch (int(i) % 6) {
    case 0: rr = v, gg = u, bb = p; break;
    case 1: rr = q, gg = v, bb = p; break;
    case 2: rr = p, gg = v, bb = u; break;
    case 3: rr = p, gg = q, bb = v; break;
    case 4: rr = u, gg = p, bb = v; break;
    default: rr = v, gg = p, bb = q; break;
  }
  r = rr * 255, g = gg * 255, b = bb * 255;
}

static inline uint8_t clamp8(float v) { return v < 0 ? 0 : v > 255 ? 255 : uint8_t(v); }

// Esegue `step` a intervalli fissi di tempo "di effetto", indipendenti dai fps
static int steps(float &acc, float dt, float interval) {
  acc += dt;
  int n = 0;
  while (acc >= interval && n < 4) acc -= interval, n++;
  if (n == 4) acc = 0;
  return n;
}

// --- Lava lamp: metaball che salgono e scendono --------------------------

static void lava(float t) {
  struct Blob { float cx, ax, fx, fy, ph, r; };
  static const Blob blobs[] = {
      {8, 4, 0.11f, 0.17f, 0.0f, 5.5f},  {20, 6, 0.07f, 0.13f, 2.1f, 6.5f},
      {32, 5, 0.13f, 0.09f, 4.2f, 5.0f}, {44, 6, 0.09f, 0.15f, 1.3f, 6.0f},
      {56, 4, 0.12f, 0.11f, 3.3f, 5.5f}, {26, 9, 0.05f, 0.07f, 5.0f, 4.5f},
      {40, 9, 0.06f, 0.05f, 0.7f, 4.0f},
  };
  constexpr int N = sizeof(blobs) / sizeof(blobs[0]);
  float bx[N], by[N], r2[N];
  for (int i = 0; i < N; i++) {
    bx[i] = blobs[i].cx + blobs[i].ax * sinf(t * blobs[i].fx * 6 + blobs[i].ph);
    by[i] = H / 2 + (H / 2 + 2) * sinf(t * blobs[i].fy * 6 + blobs[i].ph * 1.7f);
    r2[i] = blobs[i].r * blobs[i].r;
  }
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float f = 0;
      for (int i = 0; i < N; i++) {
        float dx = x - bx[i], dy = y - by[i];
        f += r2[i] / (dx * dx + dy * dy + 0.5f);
      }
      if (f >= 1) {
        float k = fminf((f - 1) / 2, 1);  // dal bordo rosso-arancio al cuore giallo
        px(x, y, 255, 40 + k * 170, k * 30);
      } else {
        float e = f * f * f * f;  // alone vicino ai blob
        float v = 1 - float(y) / H * 0.5f;  // sfondo più scuro in alto
        px(x, y, clamp8((30 + 170 * e) * v), clamp8(15 * e), clamp8(45 * (1 - e) * v));
      }
    }
}

// --- Plasma ---------------------------------------------------------------

static void plasma(float t) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float dx = x - 32, dy = y - 16;
      float v = sinf(x * 0.16f + t) + sinf(y * 0.2f + t * 0.7f) + sinf((x + y) * 0.1f + t * 0.5f) +
                sinf(sqrtf(dx * dx + dy * dy) * 0.25f - t * 1.3f);
      uint8_t r, g, b;
      hsv(v / 8 + t * 0.05f, 1, 1, r, g, b);
      px(x, y, r, g, b);
    }
}

// --- Fuoco ----------------------------------------------------------------

static uint8_t heat[H + 1][W];
static float fireAcc;

static void fire(float dt) {
  for (int s = steps(fireAcc, dt, 0.035f); s > 0; s--) {
    for (int x = 0; x < W; x++) heat[H][x] = random(140, 256);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int below2 = y + 2 <= H ? heat[y + 2][x] : heat[H][x];
        int sum = heat[y + 1][(x + W - 1) % W] + heat[y + 1][x] + heat[y + 1][(x + 1) % W] + below2;
        int v = sum / 4 - random(0, 5);
        heat[y][x] = v < 0 ? 0 : v;
      }
  }
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float h = heat[y][x] * 3;
      px(x, y, clamp8(h), clamp8(h - 255), clamp8(h - 510));
    }
}

// --- Matrix ---------------------------------------------------------------

static uint8_t trail[H][W];
static float dropY[W], dropV[W];
static float matrixAcc;

static void matrixRain(float dt) {
  for (int s = steps(matrixAcc, dt, 0.04f); s > 0; s--) {
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) trail[y][x] = trail[y][x] * 7 / 8;
    for (int x = 0; x < W; x++) {
      if (dropV[x] == 0) {
        if (random(100) < 3) dropY[x] = 0, dropV[x] = random(30, 100) / 100.0f;
        continue;
      }
      dropY[x] += dropV[x];
      if (dropY[x] >= H) dropV[x] = 0;
      else trail[int(dropY[x])][x] = 255;
    }
  }
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint8_t v = trail[y][x];
      bool head = dropV[x] != 0 && int(dropY[x]) == y;
      px(x, y, head ? 180 : 0, v, head ? 180 : v / 6);
    }
}

// --- Arcobaleno -----------------------------------------------------------

static void rainbow(float t) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint8_t r, g, b;
      hsv((x + y) / 96.0f - t * 0.2f, 1, 1, r, g, b);
      px(x, y, r, g, b);
    }
}

// --- Stelle ---------------------------------------------------------------

struct Star { float x, y, z; };
static Star stars[90];
static bool starsReady;

static void newStar(Star &s, bool anyDepth) {
  s.x = random(-1000, 1000) / 1000.0f;
  s.y = random(-1000, 1000) / 1000.0f;
  s.z = anyDepth ? random(50, 1000) / 1000.0f : 1;
}

static void starfield(float dt) {
  if (!starsReady) {
    for (auto &s : stars) newStar(s, true);
    starsReady = true;
  }
  memset(fb, 0, sizeof(fb));
  for (auto &s : stars) {
    s.z -= dt * 0.4f;
    int sx = W / 2 + s.x / s.z * 24, sy = H / 2 + s.y / s.z * 12;
    if (s.z <= 0.05f || sx < 0 || sx >= W || sy < 0 || sy >= H) {
      newStar(s, false);
      continue;
    }
    uint8_t v = clamp8((1 - s.z) * 300);
    px(sx, sy, v, v, clamp8(v + 40));
  }
}

// --- Game of Life ---------------------------------------------------------

static uint8_t life[H][W], lifeNext[H][W];  // 0 = morta, altrimenti età
static float lifeAcc;
static int lifeGen, popHistory[2], stagnant;

static void lifeSeed() {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) life[y][x] = random(100) < 35;
  lifeGen = stagnant = 0;
}

static void lifeStep() {
  int pop = 0;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      int n = 0;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
          if ((dx || dy) && life[(y + dy + H) % H][(x + dx + W) % W]) n++;
      uint8_t a = life[y][x];
      bool alive = n == 3 || (a && n == 2);
      lifeNext[y][x] = alive ? (a ? min(a + 1, 255) : 1) : 0;
      pop += alive;
    }
  memcpy(life, lifeNext, sizeof(life));
  // Popolazione uguale a due generazioni fa = bloccato o oscillatore semplice
  stagnant = pop == popHistory[1] ? stagnant + 1 : 0;
  popHistory[1] = popHistory[0];
  popHistory[0] = pop;
  if (++lifeGen > 1000 || stagnant > 30 || pop == 0) lifeSeed();
}

static void gameOfLife(float dt) {
  for (int s = steps(lifeAcc, dt, 0.12f); s > 0; s--) lifeStep();
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint8_t a = life[y][x];
      if (!a) {
        px(x, y, 0, 0, 0);
        continue;
      }
      uint8_t r, g, b;
      hsv(0.5f + a * 0.012f, 0.85f, 1, r, g, b);
      px(x, y, r, g, b);
    }
}

// --- Colore fisso ---------------------------------------------------------

static void solid(uint32_t c) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) px(x, y, c >> 16, c >> 8, c);
}

// -------------------------------------------------------------------------

void begin(VirtualMatrixPanel *display) {
  d = display;
  lifeSeed();
}

void render(int effect, float t, float dt, uint32_t color) {
  switch (effect) {
    case 0: lava(t); break;
    case 1: plasma(t); break;
    case 2: fire(dt); break;
    case 3: matrixRain(dt); break;
    case 4: rainbow(t); break;
    case 5: starfield(dt); break;
    case 6: gameOfLife(dt); break;
    default: solid(color); break;
  }
  flush();
}

}  // namespace effects

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32-VirtualMatrixPanel-I2S-DMA.h>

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

void setup() {
  Serial.begin(115200);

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
  dma->setBrightness8(60);  // bassa: meno corrente
  dma->clearScreen();

  display = new VirtualMatrixPanel(*dma, NUM_ROWS, NUM_COLS, PANEL_RES_X, PANEL_RES_Y);
  display->setPhysicalPanelScanRate(FOUR_SCAN_32PX_HIGH);
}

void testPattern() {
  const int W = PANEL_RES_X * NUM_COLS;
  const int H = PANEL_RES_Y * NUM_ROWS;

  display->fillScreen(0);
  display->drawRect(0, 0, W, H, display->color565(255, 255, 255));  // bordo
  display->drawLine(0, 0, W - 1, H - 1, display->color565(255, 0, 0));  // diagonale
  display->setTextColor(display->color565(0, 255, 0));
  display->setCursor(12, 12);
  display->print("1");
  display->setTextColor(display->color565(0, 0, 255));
  display->setCursor(44, 12);
  display->print("2");
}

void loop() {
  // Colori pieni: verifica R/G/B
  uint16_t colors[] = {display->color565(255, 0, 0), display->color565(0, 255, 0),
                       display->color565(0, 0, 255)};
  for (uint16_t c : colors) {
    display->fillScreen(c);
    delay(1000);
  }
  // Pattern geometrico: verifica mappatura pixel
  testPattern();
  delay(5000);
}

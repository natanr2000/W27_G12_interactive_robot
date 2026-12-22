#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

#define TFT_SCLK  12
#define TFT_MOSI  11
#define TFT_DC    13
#define TFT_RST   14
#define TFT_CS1   10
#define TFT_CS2    8

#define SCREEN_W  240
#define SCREEN_H  280

Adafruit_ST7789 tft1 = Adafruit_ST7789(&SPI, TFT_CS1, TFT_DC, -1);
Adafruit_ST7789 tft2 = Adafruit_ST7789(&SPI, TFT_CS2, TFT_DC, -1);

void drawEye(Adafruit_ST7789 &tft, const char* label, uint16_t eyeColor, int pupilOffsetX, bool blinking) {
  tft.fillScreen(ST77XX_BLACK);

  int cx = SCREEN_W / 2;
  int cy = 125;

  if (blinking) {
    tft.fillRoundRect(cx - 75, cy - 10, 150, 20, 10, eyeColor);
  } else {
    tft.fillRoundRect(cx - 75, cy - 75, 150, 150, 35, eyeColor);
    tft.fillCircle(cx + pupilOffsetX, cy, 32, ST77XX_BLACK);
    tft.fillCircle(cx + pupilOffsetX - 12, cy - 12, 10, ST77XX_WHITE);
  }

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(3);
  tft.setCursor(32, 235);
  tft.print(label);
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println("\n========================================");
  Serial.println("  G12 UNIT TEST: DUAL ST7789 SPI LCD");
  Serial.println("========================================");

  pinMode(TFT_CS1, OUTPUT);
  pinMode(TFT_CS2, OUTPUT);
  digitalWrite(TFT_CS1, HIGH);
  digitalWrite(TFT_CS2, HIGH);

  pinMode(TFT_RST, OUTPUT);
  digitalWrite(TFT_RST, HIGH);
  delay(50);
  digitalWrite(TFT_RST, LOW);
  delay(50);
  digitalWrite(TFT_RST, HIGH);
  delay(150);

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, -1);

  tft1.init(SCREEN_W, SCREEN_H);
  tft1.setSPISpeed(20000000);
  tft1.setRotation(0);

  tft2.init(SCREEN_W, SCREEN_H);
  tft2.setSPISpeed(20000000);
  tft2.setRotation(0);

  Serial.println("Init done. Running independent CS color test...");

  unsigned long t0 = millis();
  tft1.fillScreen(ST77XX_RED);
  unsigned long fillMs = millis() - t0;
  tft2.fillScreen(ST77XX_BLUE);
  Serial.printf("Screen 1 = RED, Screen 2 = BLUE (single full-screen fill: %lu ms)\n", fillMs);
  delay(1500);

  tft1.fillScreen(ST77XX_GREEN);
  tft2.fillScreen(ST77XX_YELLOW);
  Serial.println("Screen 1 = GREEN, Screen 2 = YELLOW");
  delay(1500);

  Serial.println("Starting independent eye animation loop...");
}

void loop() {
  unsigned long t0 = millis();
  drawEye(tft1, "LEFT (1)",  ST77XX_CYAN,    0, false);
  drawEye(tft2, "RIGHT (2)", ST77XX_MAGENTA, 0, false);
  Serial.printf("[Frame] Center look rendered (both screens) in %lu ms\n", millis() - t0);
  delay(1200);

  drawEye(tft1, "LEFT (1)",  ST77XX_CYAN,    22, false);
  drawEye(tft2, "RIGHT (2)", ST77XX_MAGENTA, 22, false);
  delay(900);

  drawEye(tft1, "LEFT (1)",  ST77XX_CYAN,   -22, false);
  drawEye(tft2, "RIGHT (2)", ST77XX_MAGENTA,-22, false);
  delay(900);

  drawEye(tft1, "LEFT (1)",  ST77XX_CYAN,    0, true);
  delay(250);
  drawEye(tft2, "RIGHT (2)", ST77XX_MAGENTA, 0, true);
  delay(250);
}

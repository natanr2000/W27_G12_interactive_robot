#pragma once
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "parameters.h"

class EyesModule {
public:
  EyesModule()
    : eyeL(&SPI, PIN_LCD_CS_L, PIN_LCD_DC, -1),
      eyeR(&SPI, PIN_LCD_CS_R, PIN_LCD_DC, -1) {}

  void begin() {
    if (!ENABLE_EYES) return;

    pinMode(PIN_LCD_RST, OUTPUT);
    digitalWrite(PIN_LCD_RST, LOW);
    delay(20);
    digitalWrite(PIN_LCD_RST, HIGH);
    delay(120);

    SPI.begin(PIN_LCD_SCLK, -1, PIN_LCD_MOSI);

    eyeL.init(LCD_WIDTH, LCD_HEIGHT);
    eyeR.init(LCD_WIDTH, LCD_HEIGHT);
    eyeL.setSPISpeed(LCD_SPI_HZ);
    eyeR.setSPISpeed(LCD_SPI_HZ);
    eyeL.setRotation(0);
    eyeR.setRotation(0);

    ready = true;
    setMood(MOOD_IDLE);
    Serial.println("[EYES] Dual displays initialized.");
  }

  bool isReady() const { return ready; }

  void setMood(RobotMood mood) {
    currentMood = mood;
    animStep = 0;
    isBlinking = false;
    lastAnimMs = millis();
    if (!ready) return;

    eyeL.fillScreen(ST77XX_BLACK);
    eyeR.fillScreen(ST77XX_BLACK);
    renderBoth(false);
  }

  void update() {
    if (!ready) return;
    unsigned long now = millis();

    if (currentMood == MOOD_IDLE) {
      if (!isBlinking && (now - lastAnimMs >= 4200)) {
        isBlinking = true;
        lastAnimMs = now;
        renderBoth(true);
      } else if (isBlinking && (now - lastAnimMs >= 160)) {
        isBlinking = false;
        lastAnimMs = now;
        renderBoth(false);
      }
    } else if (currentMood == MOOD_THINKING) {
      if (now - lastAnimMs >= 420) {
        lastAnimMs = now;
        animStep = (animStep + 1) % 4;
        renderBoth(false);
      }
    } else if (currentMood == MOOD_CALM) {
      if (now - lastAnimMs >= 650) {
        lastAnimMs = now;
        animStep = (animStep + 1) % 4;
        renderBoth(false);
      }
    }
  }

private:
  Adafruit_ST7789 eyeL;
  Adafruit_ST7789 eyeR;
  RobotMood currentMood = MOOD_IDLE;
  bool ready = false;
  bool isBlinking = false;
  uint8_t animStep = 0;
  unsigned long lastAnimMs = 0;

  void drawEye(Adafruit_ST7789 &tft, RobotMood mood, bool closed) {
    tft.fillRect(25, 50, 190, 185, ST77XX_BLACK);

    if (closed) {
      tft.fillRoundRect(40, 132, 160, 16, 8, ST77XX_CYAN);
      return;
    }

    switch (mood) {
      case MOOD_IDLE:
        tft.fillRoundRect(45, 70, 150, 140, 45, ST77XX_CYAN);
        tft.fillCircle(120, 140, 26, ST77XX_BLACK);
        break;

      case MOOD_LISTENING:
        tft.fillCircle(120, 140, 80, ST77XX_YELLOW);
        tft.fillCircle(120, 140, 22, ST77XX_BLACK);
        break;

      case MOOD_THINKING: {
        static const int offsets[4] = { -22, 0, 22, 0 };
        int dx = offsets[animStep % 4];
        tft.fillRoundRect(45, 78, 150, 124, 42, ST77XX_MAGENTA);
        tft.fillCircle(120 + dx, 134, 24, ST77XX_BLACK);
        break;
      }

      case MOOD_CALM: {
        static const int heights[4] = { 52, 76, 98, 76 };
        int h = heights[animStep % 4];
        int y = 140 - (h / 2);
        tft.fillRoundRect(40, y, 160, h, h / 2, ST77XX_BLUE);
        break;
      }

      case MOOD_HAPPY:
        tft.fillCircle(120, 155, 74, ST77XX_GREEN);
        tft.fillRect(40, 160, 160, 75, ST77XX_BLACK);
        break;

      case MOOD_ALERT:
        tft.fillRoundRect(35, 65, 170, 150, 20, ST77XX_RED);
        tft.fillRect(108, 95, 24, 65, ST77XX_WHITE);
        tft.fillCircle(120, 182, 13, ST77XX_WHITE);
        break;
    }
  }

  void renderBoth(bool closed) {
    drawEye(eyeL, currentMood, closed);
    drawEye(eyeR, currentMood, closed);
  }
};
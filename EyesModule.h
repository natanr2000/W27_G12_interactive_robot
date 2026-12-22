#pragma once
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"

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

  void setMood(RobotMood mood) {
    currentMood = mood;
    if (!ready) return;
    drawBothEyes(mood, false);
    lastBlinkMs = millis();
  }

  void update() {
    if (!ready || currentMood != MOOD_IDLE) return;
    unsigned long now = millis();
    if (!isBlinking && (now - lastBlinkMs >= 4200)) {
      isBlinking = true;
      lastBlinkMs = now;
      drawBothEyes(MOOD_IDLE, true);
    } else if (isBlinking && (now - lastBlinkMs >= 160)) {
      isBlinking = false;
      lastBlinkMs = now;
      drawBothEyes(MOOD_IDLE, false);
    }
  }

private:
  Adafruit_ST7789 eyeL;
  Adafruit_ST7789 eyeR;
  RobotMood currentMood = MOOD_IDLE;
  bool ready = false;
  bool isBlinking = false;
  unsigned long lastBlinkMs = 0;

  void drawEye(Adafruit_ST7789 &tft, RobotMood mood, bool closed) {
    tft.fillScreen(ST77XX_BLACK);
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
        tft.fillCircle(120, 140, 82, ST77XX_YELLOW);
        tft.fillCircle(120, 140, 22, ST77XX_BLACK);
        break;
      case MOOD_CALM:
        tft.fillRoundRect(40, 105, 160, 75, 35, ST77XX_BLUE);
        break;
      case MOOD_HAPPY:
        tft.fillCircle(120, 155, 75, ST77XX_GREEN);
        tft.fillRect(40, 160, 160, 80, ST77XX_BLACK);
        break;
      case MOOD_ALERT:
        tft.fillRoundRect(35, 65, 170, 150, 20, ST77XX_RED);
        tft.fillRect(108, 95, 24, 65, ST77XX_WHITE);
        tft.fillCircle(120, 182, 13, ST77XX_WHITE);
        break;
    }
  }

  void drawBothEyes(RobotMood mood, bool closed) {
    drawEye(eyeL, mood, closed);
    drawEye(eyeR, mood, closed);
  }
};
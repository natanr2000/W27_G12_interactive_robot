#pragma once
#include <Arduino.h>
#include <math.h>
#include "parameters.h"

class RadarModule {
public:
  void begin() {
    if (!ENABLE_RADAR) {
      Serial.println("[RADAR] Disabled in parameters.h.");
      return;
    }

    Serial1.setRxBufferSize(1024);
    Serial1.begin(RADAR_BAUD, SERIAL_8N1, PIN_RADAR_RX, PIN_RADAR_TX);
    delay(200);

    const uint8_t cmdEn[]    = {0xFD,0xFC,0xFB,0xFA, 0x04,0x00, 0xFF,0x00, 0x01,0x00, 0x04,0x03,0x02,0x01};
    const uint8_t cmdMulti[] = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0x90,0x00, 0x04,0x03,0x02,0x01};
    const uint8_t cmdEnd[]   = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0xFE,0x00, 0x04,0x03,0x02,0x01};
    Serial1.write(cmdEn, sizeof(cmdEn));       delay(50);
    Serial1.write(cmdMulti, sizeof(cmdMulti)); delay(50);
    Serial1.write(cmdEnd, sizeof(cmdEnd));     delay(50);

    initialized = true;
    flush();
    Serial.printf("[RADAR] Rd-03D initialized on UART1 (RX=%d, TX=%d).\n",
                  PIN_RADAR_RX, PIN_RADAR_TX);
  }

  bool update(unsigned long cooldownSec = RADAR_COOLDOWN_SEC, bool allowTrigger = true) {
    if (!ENABLE_RADAR || !initialized) return false;

    bool triggered = false;
    while (readOneFrame()) {
      lastFrameMs = millis();
      float closestCm = findClosestTargetCm(&frame[4]);

      if (closestCm > 5.0f && closestCm <= RADAR_TRIGGER_DIST_CM) {
        lastDistCm = closestCm;
        consecutiveHits++;

        unsigned long now = millis();
        unsigned long cooldownMs = cooldownSec * 1000UL;
        bool graceOk = (now >= 5000);
        bool cooldownOk = (!triggeredOnce) || (now - lastTriggerMs >= cooldownMs);

        if (allowTrigger && consecutiveHits >= RADAR_MIN_HITS && graceOk && cooldownOk) {
          triggered = true;
          triggeredOnce = true;
          lastTriggerMs = now;
          consecutiveHits = 0;
        }
      } else {
        consecutiveHits = 0;
      }
    }
    return triggered;
  }

  void flush() {
    if (!ENABLE_RADAR || !initialized) return;
    while (Serial1.available()) Serial1.read();
    frameIdx = 0;
    consecutiveHits = 0;
  }

  bool isReady() const {
    return ENABLE_RADAR && initialized && (lastFrameMs > 0) && ((millis() - lastFrameMs) < 3000);
  }

  float getLastDistanceCm() const { return lastDistCm; }

private:
  bool initialized = false;
  uint8_t frame[30];
  int frameIdx = 0;

  unsigned long lastFrameMs = 0;
  unsigned long lastTriggerMs = 0;
  bool triggeredOnce = false;
  uint8_t consecutiveHits = 0;
  float lastDistCm = 0.0f;

  int16_t decodeSignedMag(uint8_t lo, uint8_t hi) {
    uint16_t raw = (uint16_t)lo | ((uint16_t)hi << 8);
    int16_t mag = (int16_t)(raw & 0x7FFF);
    return (raw & 0x8000) ? mag : -mag;
  }

  bool readOneFrame() {
    while (Serial1.available()) {
      uint8_t b = Serial1.read();
      if      (frameIdx == 0) { if (b == 0xAA) frame[frameIdx++] = b; }
      else if (frameIdx == 1) { if (b == 0xFF) frame[frameIdx++] = b; else frameIdx = (b == 0xAA) ? 1 : 0; }
      else if (frameIdx == 2) { if (b == 0x03) frame[frameIdx++] = b; else frameIdx = (b == 0xAA) ? 1 : 0; }
      else if (frameIdx == 3) { if (b == 0x00) frame[frameIdx++] = b; else frameIdx = (b == 0xAA) ? 1 : 0; }
      else {
        frame[frameIdx++] = b;
        if (frameIdx == 30) {
          frameIdx = 0;
          if (frame[28] == 0x55 && frame[29] == 0xCC) return true;
        }
      }
    }
    return false;
  }

  float findClosestTargetCm(const uint8_t* payload) {
    float closest = -1.0f;
    for (int t = 0; t < 3; t++) {
      int o = t * 8;
      bool nonZero = false;
      for (int i = 0; i < 8; i++) if (payload[o + i] != 0) nonZero = true;
      if (!nonZero) continue;

      int16_t x = decodeSignedMag(payload[o], payload[o + 1]);
      int16_t y = decodeSignedMag(payload[o + 2], payload[o + 3]);
      float distCm = sqrtf((float)x * x + (float)y * y) / 10.0f;
      if (distCm > 0.0f && (closest < 0.0f || distCm < closest)) {
        closest = distCm;
      }
    }
    return closest;
  }
};
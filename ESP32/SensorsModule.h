#pragma once
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"
#include "parameters.h"

enum ButtonEvent {
  BTN_NONE,
  BTN_SHORT_PRESS,
  BTN_LONG_PRESS
};

class SensorsModule {
public:
  void begin() {
    pinMode(PIN_BUTTON, INPUT_PULLUP);

    if (ENABLE_HEART_RATE) {
      Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
      if (hrSensor.begin(Wire, I2C_SPEED_STANDARD)) {
        hrSensor.setup();
        hrSensor.setPulseAmplitudeRed(0x0A);
        hrSensor.setPulseAmplitudeGreen(0);
        hrReady = true;
        Serial.println("[SENSORS] Heart-rate sensor initialized.");
      } else {
        Serial.println("[SENSORS] WARNING: Heart-rate sensor not detected.");
      }
    }
  }

  ButtonEvent readButton() {
    bool pressed = (digitalRead(PIN_BUTTON) == LOW);
    unsigned long now = millis();

    if (pressed != lastRawPressed) {
      lastDebounceMs = now;
      lastRawPressed = pressed;
    }

    if ((now - lastDebounceMs) < BTN_DEBOUNCE_MS) {
      return BTN_NONE;
    }

    if (pressed && !stablePressed) {
      stablePressed = true;
      pressStartMs = now;
      longTriggered = false;
    } else if (pressed && stablePressed && !longTriggered) {
      if ((now - pressStartMs) >= BTN_LONG_PRESS_MS) {
        longTriggered = true;
        return BTN_LONG_PRESS;
      }
    } else if (!pressed && stablePressed) {
      stablePressed = false;
      if (!longTriggered) {
        return BTN_SHORT_PRESS;
      }
    }
    return BTN_NONE;
  }

  bool updateHeartRate() {
    if (!hrReady) return false;
    long irValue = hrSensor.getIR();
    lastIrValue = irValue;
    unsigned long now = millis();

    if (irValue < irThreshold) {
      fingerPresent = false;
      avgBpm = 0;
      rateCount = 0;
      return false;
    }

    if (!fingerPresent) {
      fingerPresent = true;
      fingerPlacedMs = now;
      lastBeatMs = now;
      rateCount = 0;
    }

    if (checkForBeat(irValue)) {
      long delta = now - lastBeatMs;
      lastBeatMs = now;
      float bpm = 60.0f / (delta / 1000.0f);

      if (bpm >= HR_MIN_VALID_BPM && bpm <= HR_MAX_VALID_BPM) {
        rates[rateIdx] = (uint8_t)bpm;
        rateIdx = (rateIdx + 1) % 4;
        if (rateCount < 4) rateCount++;

        int sum = 0;
        for (uint8_t i = 0; i < rateCount; i++) sum += rates[i];
        avgBpm = sum / rateCount;
      }
    }

    bool settled = (now - fingerPlacedMs) >= HR_SETTLE_MS;
    bool cooldownDone = (now - lastCalmTriggerMs) >= cooldownMs;

    if (settled && cooldownDone && rateCount >= 4 && avgBpm >= calmTriggerBpm) {
      lastCalmTriggerMs = now;
      return true;
    }
    return false;
  }

  int getAvgBpm() const { return avgBpm; }
  long getLastIR() const { return lastIrValue; }
  bool isHeartRateReady() const { return hrReady; }
  uint8_t getBeatCount() const { return rateCount; }
  bool isFingerPresent() const { return fingerPresent; }
  bool isButtonPressed() const { return stablePressed; }

  void setCalibration(long irThr, int calmBpm, unsigned long cooldown) {
    irThreshold = irThr;
    calmTriggerBpm = calmBpm;
    cooldownMs = cooldown;
  }

private:
  long irThreshold = HR_IR_THRESHOLD;
  int calmTriggerBpm = HR_CALM_TRIGGER_BPM;
  unsigned long cooldownMs = HR_TRIGGER_COOLDOWN_MS;
  bool lastRawPressed = false;
  bool stablePressed = false;
  bool longTriggered = false;
  unsigned long lastDebounceMs = 0;
  unsigned long pressStartMs = 0;

  MAX30105 hrSensor;
  bool hrReady = false;
  bool fingerPresent = false;
  unsigned long fingerPlacedMs = 0;
  unsigned long lastBeatMs = 0;
  unsigned long lastCalmTriggerMs = 0;
  uint8_t rates[4] = {0};
  uint8_t rateIdx = 0;
  uint8_t rateCount = 0;
  int avgBpm = 0;
  long lastIrValue = 0;
};
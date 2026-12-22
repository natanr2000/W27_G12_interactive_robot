#pragma once
#include <ESP32Servo.h>
#include "parameters.h"

struct MotionStep {
  uint8_t servoIndex;
  int angle;
  unsigned long holdMs;
};

class MotionModule {
public:
  void begin() {
    if (!ENABLE_MOTION) return;
    ESP32PWM::allocateTimer(0);
    ESP32PWM::allocateTimer(1);

    servo1.setPeriodHertz(50);
    servo2.setPeriodHertz(50);
    int ch1 = servo1.attach(PIN_SERVO_1, 500, 2400);
    int ch2 = servo2.attach(PIN_SERVO_2, 500, 2400);
    Serial.printf("[MOTION] Attach results -> servo1(pin %d)=%d, servo2(pin %d)=%d\n",
                  PIN_SERVO_1, ch1, PIN_SERVO_2, ch2);

    moveSafe(1, 65);
    delay(280);
    moveSafe(1, SERVO_CENTER_DEG);
    delay(280);
    moveSafe(2, 115);
    delay(280);
    moveSafe(2, SERVO_CENTER_DEG);
    ready = (ch1 >= 0 || ch2 >= 0);
    Serial.println("[MOTION] Dual servos initialized.");
  }

  bool isReady() const { return ready; }

  void runTestSweep() {
    if (!ready) {
      Serial.println("[MOTION] Servos not ready!");
      return;
    }
    Serial.println("[MOTION] Testing Servo 1 (45 -> 135 -> 90)...");
    moveSafe(1, 45);  delay(450);
    moveSafe(1, 135); delay(450);
    moveSafe(1, 90);  delay(350);

    Serial.println("[MOTION] Testing Servo 2 (45 -> 135 -> 90)...");
    moveSafe(2, 45);  delay(450);
    moveSafe(2, 135); delay(450);
    moveSafe(2, 90);  delay(350);
    Serial.println("[MOTION] Sweep test done.");
  }

  void playGesture(RobotMood mood) {
    if (!ready) return;
    stepCount = 0;
    currentStep = 0;

    switch (mood) {
      case MOOD_LISTENING:
        addStep(1, 108, 300);
        addStep(2, 102, 300);
        break;
      case MOOD_THINKING:
        addStep(1, 104, 450);
        addStep(2, 80, 450);
        addStep(1, 78, 450);
        break;
      case MOOD_CALM:
        addStep(1, 72, 900);
        addStep(1, 108, 900);
        addStep(1, 75, 900);
        addStep(1, 105, 900);
        addStep(1, SERVO_CENTER_DEG, 600);
        break;
      case MOOD_HAPPY:
        addStep(2, 118, 240);
        addStep(2, 68, 240);
        addStep(2, 118, 240);
        addStep(2, SERVO_CENTER_DEG, 280);
        break;
      case MOOD_ALERT:
        addStep(1, 58, 200);
        addStep(1, 122, 200);
        addStep(1, 58, 200);
        addStep(1, SERVO_CENTER_DEG, 240);
        break;
      case MOOD_IDLE:
      default:
        addStep(1, SERVO_CENTER_DEG, 250);
        addStep(2, SERVO_CENTER_DEG, 250);
        break;
    }

    if (stepCount > 0) {
      active = true;
      executeStep(0);
    }
  }

  void update() {
    if (!ready || !active) return;
    if (millis() - stepStartMs >= steps[currentStep].holdMs) {
      currentStep++;
      if (currentStep >= stepCount) {
        active = false;
      } else {
        executeStep(currentStep);
      }
    }
  }

private:
  Servo servo1;
  Servo servo2;
  bool ready = false;
  bool active = false;
  MotionStep steps[8];
  uint8_t stepCount = 0;
  uint8_t currentStep = 0;
  unsigned long stepStartMs = 0;

  void addStep(uint8_t idx, int deg, unsigned long holdMs) {
    if (stepCount < 8) {
      steps[stepCount++] = { idx, deg, holdMs };
    }
  }

  void moveSafe(uint8_t idx, int deg) {
    int safeDeg = constrain(deg, SERVO_MIN_DEG, SERVO_MAX_DEG);
    if (idx == 1) servo1.write(safeDeg);
    else servo2.write(safeDeg);
  }

  void executeStep(uint8_t i) {
    moveSafe(steps[i].servoIndex, steps[i].angle);
    stepStartMs = millis();
  }
};
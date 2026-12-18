#include <Arduino.h>
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"

#define I2C_SDA_PIN  4
#define I2C_SCL_PIN  5

enum SensorType { SENSOR_NONE, SENSOR_MAX3010X, SENSOR_GROVE_0X50 };
SensorType activeSensor = SENSOR_NONE;

MAX30105 particleSensor;

const byte RATE_SIZE = 4;
byte rates[RATE_SIZE];
byte rateSpot = 0;
long lastBeat = 0;
float beatsPerMinute = 0;
int beatAvg = 0;

uint8_t scanI2C(int sda, int scl) {
  Wire.end();
  delay(20);
  Wire.setPins(sda, scl);
  Wire.begin(sda, scl);
  Wire.setClock(100000);
  delay(50);

  uint8_t foundAddr = 0;
  int count = 0;
  Serial.printf("Scanning I2C on SDA=GPIO%d, SCL=GPIO%d...\n", sda, scl);
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  -> Found I2C device at 0x%02X\n", addr);
      count++;
      if (addr == 0x57 || addr == 0x50) foundAddr = addr;
      else if (foundAddr == 0) foundAddr = addr;
    }
  }
  if (count == 0) Serial.println("  -> No I2C devices found on this pin order.");
  return foundAddr;
}

uint8_t readReg8(uint8_t addr, uint8_t reg) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.endTransmission(false);
  if (Wire.requestFrom((uint8_t)addr, (uint8_t)1) == 1) {
    return Wire.read();
  }
  return 0xFF;
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  Serial.println("\n====================================================");
  Serial.println("  G12 UNIT TEST 8: I2C OPTICAL HEART RATE SENSOR");
  Serial.println("====================================================");

  uint8_t addr = scanI2C(I2C_SDA_PIN, I2C_SCL_PIN);
  if (addr == 0) {
    Serial.println("Retrying with swapped SDA/SCL (in case White/Yellow are reversed)...");
    addr = scanI2C(I2C_SCL_PIN, I2C_SDA_PIN);
    if (addr != 0) {
      Serial.println("[NOTE] Device found with SWAPPED SDA/SCL (White=SCL, Yellow=SDA)!");
    }
  }

  if (addr == 0x57) {
    uint8_t partId = readReg8(0x57, 0xFF);
    Serial.printf("Detected 0x57 | Part ID = 0x%02X (%s)\n",
                  partId,
                  (partId == 0x15) ? "MAX30102 / MAX30105" :
                  (partId == 0x11) ? "MAX30100" : "Unknown MAX3010x");

    if (particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
      activeSensor = SENSOR_MAX3010X;
      particleSensor.setup();
      particleSensor.setPulseAmplitudeRed(0x0A);
      particleSensor.setPulseAmplitudeGreen(0);
      Serial.println("[OK] MAX3010x initialized! Place index finger gently in clip and keep still...");
    } else {
      Serial.println("[ERROR] Found 0x57, but SparkFun MAX30105.begin() failed (check if Part ID is 0x11 = MAX30100).");
    }
  } else if (addr == 0x50) {
    activeSensor = SENSOR_GROVE_0X50;
    Serial.println("[OK] Detected Grove Finger-clip Heart Rate Sensor (0x50)!");
    Serial.println("Place index finger gently in clip and stay still for 10-15 seconds...");
  } else if (addr != 0) {
    Serial.printf("[INFO] Found unexpected I2C address 0x%02X. Paste this output so we can match the exact driver!\n", addr);
  } else {
    Serial.println("[FAIL] No I2C device detected. Check 3V3, GND, and the 4-pin header contact.");
  }
  Serial.println("----------------------------------------------------");
}

void loop() {
  static unsigned long lastPrintMs = 0;

  if (activeSensor == SENSOR_MAX3010X) {
    long irValue = particleSensor.getIR();

    if (irValue >= 50000 && checkForBeat(irValue)) {
      long delta = millis() - lastBeat;
      lastBeat = millis();
      beatsPerMinute = 60.0f / (delta / 1000.0f);

      if (beatsPerMinute > 35 && beatsPerMinute < 200) {
        rates[rateSpot++] = (byte)beatsPerMinute;
        rateSpot %= RATE_SIZE;

        int sum = 0;
        for (byte x = 0; x < RATE_SIZE; x++) sum += rates[x];
        beatAvg = sum / RATE_SIZE;
      }
    }

    if (millis() - lastPrintMs >= 500) {
      lastPrintMs = millis();
      if (irValue < 50000) {
        Serial.printf("IR=%ld | [No finger detected - place finger in clip]\n", irValue);
      } else {
        Serial.printf("IR=%ld | Finger=YES | Instant BPM=%.1f | Avg BPM=%d\n",
                      irValue, beatsPerMinute, beatAvg);
      }
    }
  } else if (activeSensor == SENSOR_GROVE_0X50) {
    if (millis() - lastPrintMs >= 1000) {
      lastPrintMs = millis();
      Wire.requestFrom((uint8_t)0x50, (uint8_t)1);
      if (Wire.available()) {
        uint8_t bpm = Wire.read();
        if (bpm == 0) {
          Serial.println("Grove 0x50 | BPM=0 (Waiting for steady pulse / place finger in clip)");
        } else {
          Serial.printf("Grove 0x50 | Heart Rate = %u BPM\n", bpm);
        }
      } else {
        Serial.println("Grove 0x50 | Read timeout");
      }
    }
  } else {
    delay(1000);
  }
}
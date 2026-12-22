#include <Arduino.h>
#include <math.h>

#define RADAR_RX_PIN   16
#define RADAR_TX_PIN   17
#define RADAR_BAUD     256000

const uint8_t CMD_ENABLE_CFG[]    = {0xFD,0xFC,0xFB,0xFA, 0x04,0x00, 0xFF,0x00, 0x01,0x00, 0x04,0x03,0x02,0x01};
const uint8_t CMD_SINGLE_TARGET[] = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0x80,0x00, 0x04,0x03,0x02,0x01};
const uint8_t CMD_MULTI_TARGET[]  = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0x90,0x00, 0x04,0x03,0x02,0x01};
const uint8_t CMD_END_CFG[]       = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0xFE,0x00, 0x04,0x03,0x02,0x01};

uint8_t frame[30];
int frameIdx = 0;

unsigned long grandTotalFrames = 0;
unsigned long grandTotalHits   = 0;

int16_t decodeSignedMag(uint8_t lo, uint8_t hi) {
  uint16_t raw = (uint16_t)lo | ((uint16_t)hi << 8);
  int16_t mag = (int16_t)(raw & 0x7FFF);
  return (raw & 0x8000) ? mag : -mag;
}

int sendAndReadAck(const uint8_t* cmd, size_t cmdLen, int timeoutMs = 400) {
  while (Serial1.available()) Serial1.read();
  Serial1.write(cmd, cmdLen);
  Serial1.flush();

  const uint8_t HDR[4] = {0xFD, 0xFC, 0xFB, 0xFA};
  uint8_t m = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < (unsigned long)timeoutMs) {
    if (!Serial1.available()) continue;
    uint8_t b = Serial1.read();
    if (b == HDR[m]) {
      m++;
      if (m == 4) {
        while (Serial1.available() < 2 && millis() - t0 < (unsigned long)timeoutMs) delay(1);
        if (Serial1.available() < 2) return 0;
        uint16_t dLen = Serial1.read() | ((uint16_t)Serial1.read() << 8);
        int got = 0;
        while (got < (int)dLen + 4 && millis() - t0 < (unsigned long)timeoutMs) {
          if (Serial1.available()) { Serial1.read(); got++; }
        }
        return dLen;
      }
    } else {
      m = (b == HDR[0]) ? 1 : 0;
    }
  }
  return 0;
}

bool readOneFrame() {
  while (Serial1.available()) {
    uint8_t b = Serial1.read();
    if (frameIdx == 0)      { if (b == 0xAA) frame[frameIdx++] = b; }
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

void printTargetLine(const uint8_t* payload, unsigned long fNum) {
  Serial.printf("  [HIT! Frame #%lu] ", fNum);
  for (int t = 0; t < 3; t++) {
    int o = t * 8;
    bool nonZero = false;
    for (int i = 0; i < 8; i++) if (payload[o + i] != 0) nonZero = true;
    if (nonZero) {
      int16_t x   = decodeSignedMag(payload[o], payload[o + 1]);
      int16_t y   = decodeSignedMag(payload[o + 2], payload[o + 3]);
      int16_t spd = decodeSignedMag(payload[o + 4], payload[o + 5]);
      float dist  = sqrtf((float)x * x + (float)y * y) / 10.0f;
      float ang   = atan2f((float)x, (float)y) * 180.0f / PI;
      Serial.printf("T%d: Dist=%.0fcm (X=%d, Y=%d, Ang=%.0fdeg, Spd=%dcm/s)  ",
                    t + 1, dist, x, y, ang, spd);
    }
  }
  Serial.println();
}

void runStage(const char* name, unsigned long durationMs) {
  Serial.printf("\n--- %s (%lu sec) - WALK 1-2.5m IN FRONT OF ANTENNA NOW! ---\n",
                name, durationMs / 1000);
  frameIdx = 0;
  while (Serial1.available()) Serial1.read();

  unsigned long stageFrames = 0;
  unsigned long stageHits   = 0;
  unsigned long lastLogMs   = 0;
  unsigned long tStart      = millis();

  while (millis() - tStart < durationMs) {
    if (readOneFrame()) {
      stageFrames++;
      grandTotalFrames++;

      bool anyNonZero = false;
      for (int i = 4; i < 28; i++) {
        if (frame[i] != 0) { anyNonZero = true; break; }
      }

      if (anyNonZero) {
        stageHits++;
        grandTotalHits++;
        if (millis() - lastLogMs >= 300) {
          lastLogMs = millis();
          printTargetLine(&frame[4], grandTotalFrames);
        }
      } else if (millis() - lastLogMs >= 2000) {
        lastLogMs = millis();
        Serial.printf("  [Scanning...] Stage frames: %lu | Stage hits so far: %lu\n",
                      stageFrames, stageHits);
      }
    }
  }

  Serial.printf("=> %s RESULT: Frames=%lu | Hits=%lu\n", name, stageFrames, stageHits);
}

void setup() {
  Serial.begin(115200);
  delay(2000);

  Serial.println("\n====================================================");
  Serial.println("  G12 FINAL DEFINITIVE TEST: Ai-Thinker Rd-03D");
  Serial.println("====================================================");
  Serial1.begin(RADAR_BAUD, SERIAL_8N1, RADAR_RX_PIN, RADAR_TX_PIN);
  delay(300);

  runStage("STAGE 1: COLD-BOOT PASSIVE", 12000);

  int a1 = sendAndReadAck(CMD_ENABLE_CFG, sizeof(CMD_ENABLE_CFG));
  delay(80);
  int a2 = sendAndReadAck(CMD_SINGLE_TARGET, sizeof(CMD_SINGLE_TARGET));
  delay(80);
  int a3 = sendAndReadAck(CMD_END_CFG, sizeof(CMD_END_CFG));
  delay(100);
  Serial.printf("\n[CMD Single-Target] ACKs -> Enable:%d | Single:%d | End:%d\n", a1, a2, a3);
  runStage("STAGE 2: SINGLE-TARGET MODE", 12000);

  int b1 = sendAndReadAck(CMD_ENABLE_CFG, sizeof(CMD_ENABLE_CFG));
  delay(80);
  int b2 = sendAndReadAck(CMD_MULTI_TARGET, sizeof(CMD_MULTI_TARGET));
  delay(80);
  int b3 = sendAndReadAck(CMD_END_CFG, sizeof(CMD_END_CFG));
  delay(100);
  Serial.printf("\n[CMD Multi-Target]  ACKs -> Enable:%d | Multi:%d  | End:%d\n", b1, b2, b3);
  runStage("STAGE 3: MULTI-TARGET MODE", 12000);

  Serial.println("\n====================================================");
  Serial.printf("  GRAND TOTAL: Frames=%lu | Target Hits=%lu\n", grandTotalFrames, grandTotalHits);
  if (grandTotalHits > 0) {
    Serial.println("  VERDICT: PASS! Rd-03D UART & 24GHz RF ARE WORKING!");
  } else if (grandTotalFrames > 50) {
    Serial.println("  VERDICT: FAIL - UART ALIVE, 24GHz RF DEAD (OR <4.7V POWER)");
    Serial.println("  ACTION:  If powered by a 5V wall charger, request lab replacement.");
  } else {
    Serial.println("  VERDICT: FAIL - NO UART FRAMES RECEIVED");
    Serial.println("  ACTION:  Check 5V wall charger, Common GND, and Yellow TX -> GPIO 16.");
  }
  Serial.println("====================================================\n");
}

void loop() {
  static unsigned long lastLiveMs = 0;
  if (readOneFrame()) {
    grandTotalFrames++;
    bool anyNonZero = false;
    for (int i = 4; i < 28; i++) if (frame[i] != 0) { anyNonZero = true; break; }
    if (anyNonZero && millis() - lastLiveMs >= 400) {
      lastLiveMs = millis();
      printTargetLine(&frame[4], grandTotalFrames);
    }
  }
}

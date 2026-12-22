#include <Arduino.h>
#include <math.h>

#define RADAR_RX_PIN   16
#define RADAR_TX_PIN   17
#define RADAR_BAUD     256000

const uint8_t CMD_ENABLE_CFG[]    = {0xFD,0xFC,0xFB,0xFA, 0x04,0x00, 0xFF,0x00, 0x01,0x00, 0x04,0x03,0x02,0x01};
const uint8_t CMD_MULTI_TARGET[]  = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0x90,0x00, 0x04,0x03,0x02,0x01};
const uint8_t CMD_SINGLE_TARGET[] = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0x80,0x00, 0x04,0x03,0x02,0x01};
const uint8_t CMD_END_CFG[]       = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0xFE,0x00, 0x04,0x03,0x02,0x01};

uint8_t frame[30];
int frameIdx = 0;

unsigned long rawBootBytes = 0, totalFrames = 0, totalHits = 0, totalBadTails = 0;
int acksOk = 0, cmdsSent = 0;

int16_t decodeSignedMag(uint8_t lo, uint8_t hi) {
  uint16_t raw = (uint16_t)lo | ((uint16_t)hi << 8);
  int16_t mag = (int16_t)(raw & 0x7FFF);
  return (raw & 0x8000) ? mag : -mag;
}

void printHex(const uint8_t* buf, size_t len) {
  for (size_t i = 0; i < len; i++) Serial.printf("%02X ", buf[i]);
}

void checkPassiveRawBytes(unsigned long durationMs) {
  while (Serial1.available()) Serial1.read();
  Serial.printf("\n[Step 0] Passive RX check (%lu ms, no TX sent)...\n", durationMs);
  uint8_t sample[16];
  size_t sampleLen = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < durationMs) {
    while (Serial1.available()) {
      uint8_t b = Serial1.read();
      rawBootBytes++;
      if (sampleLen < sizeof(sample)) sample[sampleLen++] = b;
    }
  }
  Serial.printf("  Raw bytes: %lu (%.0f B/s)", rawBootBytes, rawBootBytes * 1000.0f / durationMs);
  if (sampleLen > 0) { Serial.print(" | First bytes: "); printHex(sample, sampleLen); }
  Serial.println();
}

bool sendCmdAndLogAck(const char* label, const uint8_t* cmd, size_t cmdLen, int timeoutMs = 500) {
  cmdsSent++;
  while (Serial1.available()) Serial1.read();
  Serial1.write(cmd, cmdLen);
  Serial1.flush();

  const uint8_t HDR[4] = {0xFD, 0xFC, 0xFB, 0xFA};
  uint8_t ackBuf[64];
  uint8_t m = 0;
  unsigned long t0 = millis();

  while (millis() - t0 < (unsigned long)timeoutMs) {
    if (!Serial1.available()) continue;
    uint8_t b = Serial1.read();
    if (b == HDR[m]) {
      if (++m == 4) {
        while (Serial1.available() < 2 && millis() - t0 < (unsigned long)timeoutMs) delay(1);
        if (Serial1.available() < 2) break;
        uint16_t dLen = Serial1.read() | ((uint16_t)Serial1.read() << 8);
        if (dLen > sizeof(ackBuf) - 4) { Serial.printf("  [%-13s] Invalid ACK len=%u\n", label, dLen); return false; }
        size_t need = dLen + 4, got = 0;
        while (got < need && millis() - t0 < (unsigned long)timeoutMs) {
          if (Serial1.available()) ackBuf[got++] = Serial1.read();
        }
        Serial.printf("  [%-13s] ACK(len=%2u): ", label, dLen);
        printHex(ackBuf, got);
        if (got >= 4) {
          uint16_t ackCmd = ackBuf[0] | ((uint16_t)ackBuf[1] << 8);
          uint16_t status = ackBuf[2] | ((uint16_t)ackBuf[3] << 8);
          bool ok = (status == 0);
          if (ok) acksOk++;
          Serial.printf("| Cmd=0x%04X Status=%s(0x%04X)\n", ackCmd, ok ? "OK" : "FAIL", status);
          return ok;
        }
        Serial.println("| Truncated");
        return false;
      }
    } else {
      m = (b == HDR[0]) ? 1 : 0;
    }
  }
  Serial.printf("  [%-13s] NO ACK (timeout %dms)\n", label, timeoutMs);
  return false;
}

bool readOneFrame(unsigned long &badTails) {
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
        badTails++;
      }
    }
  }
  return false;
}

void processTargets(const uint8_t* p, unsigned long fNum, bool doPrint, float &minD, float &maxD) {
  if (doPrint) Serial.printf("  [HIT #%lu] ", fNum);
  for (int t = 0; t < 3; t++) {
    int o = t * 8;
    bool nonZero = false;
    for (int i = 0; i < 8; i++) if (p[o + i] != 0) { nonZero = true; break; }
    if (nonZero) {
      int16_t x    = decodeSignedMag(p[o], p[o + 1]);
      int16_t y    = decodeSignedMag(p[o + 2], p[o + 3]);
      int16_t spd  = decodeSignedMag(p[o + 4], p[o + 5]);
      uint16_t res = p[o + 6] | ((uint16_t)p[o + 7] << 8);
      float dist   = sqrtf((float)x * x + (float)y * y) / 10.0f;
      float ang    = atan2f((float)x, (float)y) * 180.0f / PI;
      if (dist < minD) minD = dist;
      if (dist > maxD) maxD = dist;
      if (doPrint) {
        Serial.printf("T%d: Dist=%.0fcm (X=%d, Y=%d, Ang=%.0fdeg, Spd=%dcm/s, Res=%umm)  ",
                      t + 1, dist, x, y, ang, spd, res);
      }
    }
  }
  if (doPrint) Serial.println();
}

void sampleFrames(const char* stageName, unsigned long durationMs) {
  Serial.printf("\n--- %s (%lu sec) - WALK 0.5-2.5m IN FRONT OF ANTENNA ---\n", stageName, durationMs / 1000);
  frameIdx = 0;
  while (Serial1.available()) Serial1.read();

  unsigned long frames = 0, hits = 0, badTails = 0, lastLog = 0, tStart = millis();
  float minD = 9999.0f, maxD = 0.0f;
  bool printedHitRaw = false;

  while (millis() - tStart < durationMs) {
    if (readOneFrame(badTails)) {
      frames++; totalFrames++;
      bool anyNonZero = false;
      for (int i = 4; i < 28; i++) if (frame[i] != 0) { anyNonZero = true; break; }

      if (frames == 1) { Serial.print("  [RAW #1]  "); printHex(frame, 30); Serial.println(); }
      if (anyNonZero) {
        hits++; totalHits++;
        if (!printedHitRaw) { printedHitRaw = true; Serial.print("  [RAW HIT] "); printHex(frame, 30); Serial.println(); }
        bool doPrint = (millis() - lastLog >= 350);
        if (doPrint) lastLog = millis();
        processTargets(&frame[4], totalFrames, doPrint, minD, maxD);
      } else if (millis() - lastLog >= 2000) {
        lastLog = millis();
        Serial.printf("  [Empty payload] frames=%lu | hits=%lu | badTails=%lu\n", frames, hits, badTails);
      }
    }
  }
  totalBadTails += badTails;
  float fps = frames * 1000.0f / durationMs;
  Serial.printf("=> %s: Frames=%lu (%.1f Hz, expected ~10Hz) | BadTails=%lu | Hits=%lu",
                stageName, frames, fps, badTails, hits);
  if (hits > 0) Serial.printf(" | DistRange=%.0f..%.0fcm", minD, maxD);
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("\n=== G12 Final Unit Test: Ai-Thinker Rd-03D ===");

  Serial1.setRxBufferSize(1024);
  Serial1.begin(RADAR_BAUD, SERIAL_8N1, RADAR_RX_PIN, RADAR_TX_PIN);
  delay(500);

  checkPassiveRawBytes(2000);

  Serial.println("\n[Step 1] Multi-Target Mode");
  sendCmdAndLogAck("ENABLE_CFG",    CMD_ENABLE_CFG,    sizeof(CMD_ENABLE_CFG));    delay(80);
  sendCmdAndLogAck("MULTI_TARGET",  CMD_MULTI_TARGET,  sizeof(CMD_MULTI_TARGET));  delay(80);
  sendCmdAndLogAck("END_CFG",       CMD_END_CFG,       sizeof(CMD_END_CFG));       delay(200);
  sampleFrames("MULTI-TARGET", 15000);

  Serial.println("\n[Step 2] Single-Target Mode");
  sendCmdAndLogAck("ENABLE_CFG",    CMD_ENABLE_CFG,    sizeof(CMD_ENABLE_CFG));    delay(80);
  sendCmdAndLogAck("SINGLE_TARGET", CMD_SINGLE_TARGET, sizeof(CMD_SINGLE_TARGET)); delay(80);
  sendCmdAndLogAck("END_CFG",       CMD_END_CFG,       sizeof(CMD_END_CFG));       delay(200);
  sampleFrames("SINGLE-TARGET", 10000);

  Serial.println("\n=======================================================");
  Serial.printf("  SUMMARY: BootBytes=%lu | ACKs=%d/%d | Frames=%lu | BadTails=%lu | Hits=%lu\n",
                rawBootBytes, acksOk, cmdsSent, totalFrames, totalBadTails, totalHits);
  Serial.println("=======================================================\n");
}

void loop() {
  static unsigned long liveFrames = 0, liveBad = 0, lastPrint = 0;
  float dummyMin = 9999.0f, dummyMax = 0.0f;
  if (readOneFrame(liveBad)) {
    liveFrames++;
    bool anyNonZero = false;
    for (int i = 4; i < 28; i++) if (frame[i] != 0) { anyNonZero = true; break; }
    if (anyNonZero && millis() - lastPrint >= 400) {
      lastPrint = millis();
      processTargets(&frame[4], liveFrames, true, dummyMin, dummyMax);
    } else if (!anyNonZero && millis() - lastPrint >= 3000) {
      lastPrint = millis();
      Serial.printf("  [LIVE] Stream alive | frames=%lu | badTails=%lu | targets=0\n", liveFrames, liveBad);
    }
  }
}

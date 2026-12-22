#include <Arduino.h>
#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  delay(2000);

  Serial.println("\n========================================");
  Serial.println("  G12 UNIT TEST: ESP32-S3 BOARD CHECK");
  Serial.println("========================================");

  Serial.printf("Chip Model:      %s (Rev %d)\n", ESP.getChipModel(), ESP.getChipRevision());
  Serial.printf("CPU Cores:       %d @ %d MHz\n", ESP.getChipCores(), ESP.getCpuFreqMHz());

  uint32_t flashBytes = ESP.getFlashChipSize();
  Serial.printf("Flash Size:      %.2f MB (%u bytes)\n", flashBytes / (1024.0 * 1024.0), flashBytes);

  Serial.printf("Internal Heap:   %u bytes free / %u bytes total\n", ESP.getFreeHeap(), ESP.getHeapSize());

  bool psramOk = false;
  if (psramFound()) {
    size_t psramTotal = ESP.getPsramSize();
    size_t psramFree  = ESP.getFreePsram();
    Serial.printf("PSRAM Detected:  YES -> %.2f MB (%u bytes total, %u bytes free)\n",
                  psramTotal / (1024.0 * 1024.0), psramTotal, psramFree);

    const size_t testSize = 1024 * 1024;
    uint8_t* testBuf = (uint8_t*)ps_malloc(testSize);
    if (testBuf != nullptr) {
      for (size_t i = 0; i < testSize; i++) {
        testBuf[i] = (uint8_t)(i & 0xFF);
      }
      bool match = true;
      for (size_t i = 0; i < testSize; i++) {
        if (testBuf[i] != (uint8_t)(i & 0xFF)) {
          match = false;
          break;
        }
      }
      free(testBuf);
      psramOk = match;
      Serial.printf("PSRAM 1MB R/W:   %s\n", match ? "PASS" : "FAIL (data mismatch)");
    } else {
      Serial.println("PSRAM 1MB R/W:   FAIL (ps_malloc returned NULL)");
    }
  } else {
    Serial.println("PSRAM Detected:  NO! Check Tools -> PSRAM -> OPI PSRAM");
  }

  Serial.println("\nScanning nearby Wi-Fi networks...");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(100);

  int n = WiFi.scanNetworks();
  bool wifiOk = (n > 0);
  if (n <= 0) {
    Serial.println("Wi-Fi Scan:      NO networks found (check antenna / RF)");
  } else {
    Serial.printf("Wi-Fi Scan:      PASS (%d networks found)\n", n);
    int limit = min(n, 5);
    for (int i = 0; i < limit; i++) {
      Serial.printf("  %d) %s (RSSI: %d dBm)\n", i + 1, WiFi.SSID(i).c_str(), WiFi.RSSI(i));
    }
  }
  WiFi.scanDelete();

  bool flashOk = (flashBytes >= 16 * 1024 * 1024);
  Serial.println("----------------------------------------");
  Serial.printf("SUMMARY -> Flash 16MB: %s | PSRAM 8MB: %s | Wi-Fi: %s\n",
                flashOk ? "PASS" : "CHECK",
                psramOk ? "PASS" : "FAIL",
                wifiOk  ? "PASS" : "CHECK");
  Serial.println("========================================\n");
}

void loop() {
  static unsigned long lastBeat = 0;
  if (millis() - lastBeat >= 5000) {
    lastBeat = millis();
    Serial.printf("[Heartbeat] Uptime: %lu s | Free Heap: %u | Free PSRAM: %u\n",
                  millis() / 1000, ESP.getFreeHeap(), ESP.getFreePsram());
  }
}

#include <WiFi.h>
#include <WiFiManager.h>

WiFiManager wm;

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println("\n=== WiFiManager Captive Portal Unit Test ===");
  Serial.println("Tip: Type 'r' + Enter anytime to wipe saved Wi-Fi and reopen the portal.");

  wm.setConfigPortalTimeout(180);

  unsigned long tStart = millis();
  bool connected = wm.autoConnect("CompanionRobot-G12");
  unsigned long elapsed = millis() - tStart;

  if (!connected) {
    Serial.println("FAILED: Portal timed out or Wi-Fi connection failed. Restarting...");
    delay(2000);
    ESP.restart();
  }

  Serial.println("SUCCESS! Connected to Wi-Fi via WiFiManager.");
  Serial.print("SSID: ");
  Serial.println(WiFi.SSID());
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  Serial.printf("Time to connect: %lu ms\n", elapsed);
  Serial.println("Press 'R' on ESP32 to verify auto-reconnect, or type 'r' + Enter to reset Wi-Fi.");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'r' || c == 'R') {
      Serial.println("Wiping saved Wi-Fi credentials and restarting into Captive Portal...");
      wm.resetSettings();
      delay(500);
      ESP.restart();
    }
  }
}
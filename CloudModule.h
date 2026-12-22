#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"
#include "secrets.h"

class CloudModule {
public:
  bool begin() {
    if (!ENABLE_CLOUD) return false;
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("[CLOUD] Connecting to Wi-Fi");

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < 15000) {
      delay(300);
      Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("[CLOUD] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
      return true;
    }
    Serial.println("[CLOUD] WARNING: Wi-Fi connection failed (offline mode).");
    return false;
  }

  bool isConnected() const {
    return ENABLE_CLOUD && (WiFi.status() == WL_CONNECTED);
  }

  bool sendEmergencyAlert(const char* messageText) {
    if (!isConnected()) return false;
    unsigned long t0 = millis();

    String url = String("https://api.telegram.org/bot") + TELEGRAM_BOT_TOKEN + "/sendMessage";
    DynamicJsonDocument doc(256);
    doc["chat_id"] = TELEGRAM_CHAT_ID;
    doc["text"] = messageText;
    String body;
    serializeJson(doc, body);

    for (int attempt = 1; attempt <= 2; attempt++) {
      WiFiClientSecure client;
      client.setInsecure();
      HTTPClient http;
      http.setTimeout(4500);

      if (http.begin(client, url)) {
        http.addHeader("Content-Type", "application/json");
        int code = http.POST(body);
        http.end();
        Serial.printf("[CLOUD] Emergency alert attempt %d -> HTTP %d (%lu ms)\n",
                      attempt, code, millis() - t0);
        if (code == 200) return true;
      }
    }
    return false;
  }

  bool logEvent(const char* eventType, const char* detail) {
    if (!isConnected()) return false;
    String url = String(FIREBASE_URL) + "/logs.json";

    DynamicJsonDocument doc(256);
    doc["event"] = eventType;
    doc["detail"] = detail;
    doc["uptime_ms"] = millis();
    String body;
    serializeJson(doc, body);

    return sendFirebaseRequest("POST", url, body);
  }

  bool updateStatus(const char* stateName, int bpm) {
    if (!isConnected()) return false;
    String url = String(FIREBASE_URL) + "/status.json";

    DynamicJsonDocument doc(256);
    doc["state"] = stateName;
    doc["bpm"] = bpm;
    doc["uptime_ms"] = millis();
    String body;
    serializeJson(doc, body);

    return sendFirebaseRequest("PUT", url, body);
  }

  bool pollCommand(String &outType) {
    if (!isConnected()) return false;
    unsigned long now = millis();
    if (now - lastPollMs < CLOUD_POLL_INTERVAL_MS) return false;
    lastPollMs = now;

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(3000);
    String url = String(FIREBASE_URL) + "/command.json";

    if (!http.begin(client, url)) return false;
    int code = http.GET();
    if (code != 200) {
      http.end();
      return false;
    }

    String payload = http.getString();
    http.end();
    if (payload == "null" || payload.length() < 2) return false;

    DynamicJsonDocument doc(256);
    if (deserializeJson(doc, payload) != DeserializationError::Ok) return false;

    long cmdId = doc["id"] | 0L;
    const char* cmdType = doc["type"] | "";
    if (cmdId != 0 && cmdId != lastCommandId && strlen(cmdType) > 0) {
      lastCommandId = cmdId;
      outType = String(cmdType);
      Serial.printf("[CLOUD] Remote command received: %s (id=%ld)\n", cmdType, cmdId);
      return true;
    }
    return false;
  }

private:
  unsigned long lastPollMs = 0;
  long lastCommandId = 0;

  bool sendFirebaseRequest(const char* method, const String &url, const String &body) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(3500);

    if (!http.begin(client, url)) return false;
    http.addHeader("Content-Type", "application/json");
    int code = http.sendRequest(method, body);
    http.end();
    Serial.printf("[CLOUD] Firebase %s -> HTTP %d\n", method, code);
    return (code >= 200 && code < 300);
  }
};
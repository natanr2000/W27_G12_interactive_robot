#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "parameters.h"
#include "SECRETS.h"
#if ENABLE_WIFI_PORTAL
#include <WiFiManager.h>
#endif

struct RobotConfig {
  int  calmTriggerBpm     = HR_CALM_TRIGGER_BPM;
  int  emergencyBpm       = HR_EMERGENCY_BPM;
  bool hrEmergencyEnabled = (HR_EMERGENCY_ENABLED_DEFAULT != 0);
  long irThreshold        = HR_IR_THRESHOLD;
  unsigned long cooldownMs = HR_TRIGGER_COOLDOWN_MS;
  bool diagMode           = false;
};

class CloudModule {
public:
  bool begin() {
    if (!ENABLE_CLOUD) return false;
    WiFi.mode(WIFI_STA);

    if (strlen(WIFI_SSID) > 0) {
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      Serial.print("[CLOUD] Connecting to Wi-Fi");
      unsigned long start = millis();
      while (WiFi.status() != WL_CONNECTED && (millis() - start) < 15000) {
        delay(300);
        Serial.print(".");
      }
      Serial.println();
    }

#if ENABLE_WIFI_PORTAL
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("[CLOUD] Opening Wi-Fi setup portal: CompanionRobot-G12");
      WiFiManager wm;
      wm.setConfigPortalTimeout(WIFI_PORTAL_TIMEOUT_S);
      wm.autoConnect("CompanionRobot-G12");
    }
#endif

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
    DynamicJsonDocument doc(512);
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

  bool logEvent(const char* eventType, const char* detail, int bpm = -1) {
    if (!isConnected()) return false;
    String url = String(FIREBASE_URL) + "/logs.json";

    DynamicJsonDocument doc(1024);
    doc["event"] = eventType;
    doc["detail"] = detail;
    doc["uptime_ms"] = millis();
    if (bpm >= 0) doc["bpm"] = bpm;
    doc["ts"][".sv"] = "timestamp";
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
    doc["ts"][".sv"] = "timestamp";
    String body;
    serializeJson(doc, body);

    return sendFirebaseRequest("PUT", url, body);
  }

  bool logBpm(int bpm, const char* stateName) {
    if (!isConnected() || bpm <= 0) return false;
    String url = String(FIREBASE_URL) + "/bpm_history.json";

    DynamicJsonDocument doc(192);
    doc["bpm"] = bpm;
    doc["state"] = stateName;
    doc["ts"][".sv"] = "timestamp";
    String body;
    serializeJson(doc, body);

    return sendFirebaseRequest("POST", url, body);
  }

  bool updateDiagnostics(DynamicJsonDocument &doc) {
    if (!isConnected()) return false;
    String url = String(FIREBASE_URL) + "/diagnostics.json";
    doc["wifi_ssid"] = WiFi.SSID();
    doc["wifi_rssi"] = WiFi.RSSI();
    doc["ip"] = WiFi.localIP().toString();
    doc["free_heap"] = ESP.getFreeHeap();
    doc["free_psram"] = ESP.getFreePsram();
    doc["uptime_ms"] = millis();
    doc["ts"][".sv"] = "timestamp";
    String body;
    serializeJson(doc, body);
    return sendFirebaseRequest("PUT", url, body);
  }

  bool fetchConfig(RobotConfig &cfg) {
    String payload;
    if (!getJson("/config.json", payload)) return false;
    if (payload == "null" || payload.length() < 2) return false;

    DynamicJsonDocument doc(512);
    if (deserializeJson(doc, payload) != DeserializationError::Ok) return false;

    cfg.calmTriggerBpm = doc["calm_trigger_bpm"] | cfg.calmTriggerBpm;
    cfg.emergencyBpm   = doc["emergency_bpm"]    | cfg.emergencyBpm;
    cfg.irThreshold    = doc["ir_threshold"]     | cfg.irThreshold;
    long cooldownS     = doc["cooldown_s"]       | (long)(cfg.cooldownMs / 1000);
    cfg.cooldownMs     = (unsigned long)cooldownS * 1000UL;
    if (!doc["hr_emergency_enabled"].isNull()) {
      cfg.hrEmergencyEnabled = doc["hr_emergency_enabled"].as<bool>();
    }
    if (!doc["diag_mode"].isNull()) {
      cfg.diagMode = doc["diag_mode"].as<bool>();
    }
    Serial.printf("[CLOUD] Config loaded: calm=%d emerg=%d(auto=%d) ir=%ld cooldown=%lus diag=%d\n",
                  cfg.calmTriggerBpm, cfg.emergencyBpm, cfg.hrEmergencyEnabled ? 1 : 0,
                  cfg.irThreshold, cfg.cooldownMs / 1000, cfg.diagMode ? 1 : 0);
    return true;
  }

  bool pollCommand(String &outType) {
    if (!isConnected()) return false;
    unsigned long now = millis();
    if (now - lastPollMs < CLOUD_POLL_INTERVAL_MS) return false;
    lastPollMs = now;

    String payload;
    if (!getJson("/command.json", payload)) return false;
    bool firstPoll = !commandSeen;
    commandSeen = true;
    if (payload == "null" || payload.length() < 2) return false;

    DynamicJsonDocument doc(256);
    if (deserializeJson(doc, payload) != DeserializationError::Ok) return false;

    long cmdId = doc["id"] | 0L;
    const char* cmdType = doc["type"] | "";
    if (cmdId != 0 && cmdId != lastCommandId && strlen(cmdType) > 0) {
      lastCommandId = cmdId;
      if (firstPoll) return false;
      outType = String(cmdType);
      Serial.printf("[CLOUD] Remote command received: %s (id=%ld)\n", cmdType, cmdId);
      return true;
    }
    return false;
  }

private:
  unsigned long lastPollMs = 0;
  long lastCommandId = 0;
  bool commandSeen = false;

  bool getJson(const char* path, String &outPayload) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(3000);
    String url = String(FIREBASE_URL) + path;

    if (!http.begin(client, url)) return false;
    int code = http.GET();
    if (code != 200) {
      http.end();
      return false;
    }
    outPayload = http.getString();
    http.end();
    return true;
  }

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
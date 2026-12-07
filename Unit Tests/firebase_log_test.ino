#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const String FIREBASE_URL = "https://companion-robot-g12-default-rtdb.europe-west1.firebasedatabase.app";

void runFirebaseTest() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi not connected.");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  client.setHandshakeTimeout(15);
  http.setTimeout(15000);

  String postUrl = FIREBASE_URL + "/logs.json";
  String payload = "{\"device\":\"ESP32_DevKit_V1\",\"behavior\":\"Calming\",\"event\":\"unit_test_log\",\"uptime_ms\":" + String(millis()) + "}";

  Serial.println("1) Writing log entry to Firebase (POST)...");
  unsigned long tWriteStart = millis();

  http.begin(client, postUrl);
  http.addHeader("Content-Type", "application/json");
  int postCode = http.POST(payload);
  String postResponse = http.getString();
  unsigned long writeElapsed = millis() - tWriteStart;
  http.end();

  Serial.printf("POST HTTP Code: %d (elapsed: %lu ms)\n", postCode, writeElapsed);
  Serial.println("POST Response: " + postResponse);

  if (postCode != 200) {
    Serial.println("WRITE FAILED! Check Database URL and Test Mode rules.");
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, postResponse);
  const char* key = doc["name"];
  if (err || !key) {
    Serial.println("Failed to parse record key from POST response.");
    return;
  }
  String recordKey = String(key);

  String getUrl = FIREBASE_URL + "/logs/" + recordKey + ".json";
  Serial.println("2) Reading log entry back from Firebase (GET)...");
  unsigned long tReadStart = millis();

  http.begin(client, getUrl);
  int getCode = http.GET();
  String getResponse = http.getString();
  unsigned long readElapsed = millis() - tReadStart;
  http.end();

  Serial.printf("GET HTTP Code: %d (elapsed: %lu ms)\n", getCode, readElapsed);
  Serial.println("GET Response: " + getResponse);

  if (getCode == 200 && getResponse.indexOf("unit_test_log") != -1) {
    Serial.println("SUCCESS! Firebase write & read verified.");
  } else {
    Serial.println("READ FAILED or data mismatch.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi connection FAILED! Check SSID, password, and 2.4GHz band.");
    return;
  }

  Serial.print("Wi-Fi connected! IP: ");
  Serial.println(WiFi.localIP());

  runFirebaseTest();
  Serial.println("Type 't' and press Enter in Serial Monitor to run another write/read test.");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 't' || c == 'T') {
      runFirebaseTest();
    }
  }
}
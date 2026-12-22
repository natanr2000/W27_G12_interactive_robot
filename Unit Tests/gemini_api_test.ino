#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

const char* WIFI_SSID      = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD  = "YOUR_WIFI_PASSWORD";
const char* GEMINI_API_KEY = "YOUR_AQ_KEY_HERE";

void runGeminiTest() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi not connected.");
    return;
  }

  String apiKey = String(GEMINI_API_KEY);
  apiKey.trim();

  if (apiKey.indexOf("YOUR_") != -1 || apiKey.length() < 30) {
    Serial.println("ERROR: Replace YOUR_AQ_KEY_HERE with your full AQ key.");
    return;
  }

  Serial.printf("Key check -> length: %d | start: %s | end: %s\n",
                apiKey.length(),
                apiKey.substring(0, 6).c_str(),
                apiKey.substring(apiKey.length() - 4).c_str());

  JsonDocument reqDoc;
  JsonArray contents = reqDoc["contents"].to<JsonArray>();
  JsonObject contentObj = contents.add<JsonObject>();
  JsonArray parts = contentObj["parts"].to<JsonArray>();
  JsonObject partObj = parts.add<JsonObject>();
  partObj["text"] = "You are a gentle companion robot. Reply in one short, warm sentence to: I feel a bit stressed right now.";

  String requestBody;
  serializeJson(reqDoc, requestBody);

  String url = "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.5-flash-lite:generateContent";

  for (int attempt = 1; attempt <= 3; attempt++) {
    WiFiClientSecure client;
    client.setInsecure();
    client.setHandshakeTimeout(15);

    HTTPClient http;
    http.setConnectTimeout(15000);
    http.setTimeout(20000);

    Serial.printf("Attempt %d/3: Sending HTTPS POST to Gemini (gemini-3.5-flash-lite)...\n", attempt);
    unsigned long tStart = millis();

    http.begin(client, url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-goog-api-key", apiKey);

    int httpCode = http.POST(requestBody);
    String response = http.getString();
    unsigned long elapsed = millis() - tStart;
    http.end();

    Serial.printf("HTTP Code: %d (elapsed: %lu ms)\n", httpCode, elapsed);

    if (httpCode == 200) {
      JsonDocument resDoc;
      DeserializationError err = deserializeJson(resDoc, response);
      if (err) {
        Serial.print("JSON parse failed: ");
        Serial.println(err.c_str());
        return;
      }

      const char* reply = resDoc["candidates"][0]["content"]["parts"][0]["text"];
      if (reply) {
        Serial.println("SUCCESS! Parsed AI reply:");
        Serial.println(reply);
      } else {
        Serial.println("HTTP 200 received, but reply text was empty.");
      }
      return;
    }

    Serial.println("Error response:");
    Serial.println(response);

    if (httpCode == 503 && attempt < 3) {
      Serial.println("Model temporarily busy (503). Retrying in 3 seconds...");
      delay(3000);
    } else {
      return;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);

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
    Serial.println("Wi-Fi connection FAILED!");
    return;
  }

  Serial.print("Wi-Fi connected! IP: ");
  Serial.println(WiFi.localIP());

  runGeminiTest();
  Serial.println("Type 'g' and press Enter in Serial Monitor to test again.");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'g' || c == 'G') {
      runGeminiTest();
    }
  }
}

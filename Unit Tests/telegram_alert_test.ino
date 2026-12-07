#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* BOT_TOKEN     = "YOUR_BOT_TOKEN";
const char* CHAT_ID       = "9252938721";

WiFiClientSecure securedClient;
UniversalTelegramBot bot(BOT_TOKEN, securedClient);

void sendTestAlert() {
  Serial.println("Sending Telegram emergency alert...");
  unsigned long tStart = millis();

  String msg = "EMERGENCY ALERT TEST (Group 12)\n";
  msg += "Interactive Companion Robot - Help button unit test.";

  bool ok = bot.sendMessage(CHAT_ID, msg, "");
  unsigned long elapsed = millis() - tStart;

  if (ok) {
    Serial.print("SUCCESS! Alert sent in ");
    Serial.print(elapsed);
    Serial.println(" ms");
  } else {
    Serial.print("FAILED to send alert (elapsed ");
    Serial.print(elapsed);
    Serial.println(" ms)");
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

  securedClient.setInsecure();

  sendTestAlert();
  Serial.println("Type 's' and press Enter in Serial Monitor to send another alert.");
}

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 's' || c == 'S') {
      sendTestAlert();
    }
  }
}
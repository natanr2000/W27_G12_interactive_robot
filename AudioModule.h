#pragma once
#include <Arduino.h>
#include <ESP_I2S.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <mbedtls/base64.h>
#include "config.h"
#include "secrets.h"

#if ENABLE_AUDIO
#include "Audio.h"
#endif

typedef void (*TickCallback)();

class AudioModule {
public:
  void begin() {
#if ENABLE_AUDIO
    Serial.println("[AUDIO] Half-duplex voice module ready (PSRAM WAV + AI + TTS).");
#else
    Serial.println("[AUDIO] Disabled in config.h.");
#endif
  }

  bool runVoiceTurn(String &outReply, RobotMood &outMood, TickCallback onTick = nullptr) {
#if !ENABLE_AUDIO
    Serial.println("[AUDIO] Audio disabled.");
    return false;
#else
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("[AUDIO] No Wi-Fi connection.");
      return false;
    }

    unsigned long t0 = millis();
    size_t wavSize = 0;
    uint8_t *wavBuf = recordWavToPsram(wavSize, onTick);
    if (!wavBuf) {
      Serial.println("[AUDIO] Recording failed.");
      return false;
    }
    Serial.printf("[AUDIO] Recorded %u bytes in %lu ms\n", (unsigned)wavSize, millis() - t0);

    unsigned long t1 = millis();
    bool ok = sendAudioToAI(wavBuf, wavSize, outReply, outMood);
    // wavBuf משוחרר בתוך sendAudioToAI מיד אחרי הקידוד
    Serial.printf("[AUDIO] AI roundtrip: %lu ms (ok=%d)\n", millis() - t1, ok ? 1 : 0);
    return ok;
#endif
  }

  // צליל בדיקה מקומי (440Hz) לאימות פיזי של הרמקול ופין DIN=39 בלי תלות ברשת
  void playTestTone() {
    I2SClass spk;
    spk.setPins(PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_SPK_DIN, -1);
    if (!spk.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
      Serial.println("[AUDIO] ERROR: Test tone I2S begin failed!");
      return;
    }

    int16_t buf[256];
    for (int block = 0; block < 50; block++) {
      for (int i = 0; i < 128; i++) {
        float phase = 2.0f * PI * 440.0f * (block * 128 + i) / 16000.0f;
        int16_t sample = (int16_t)(sinf(phase) * 7000.0f);
        buf[i * 2]     = sample;
        buf[i * 2 + 1] = sample;
      }
      spk.write((uint8_t *)buf, sizeof(buf));
    }
    spk.end();
    delay(30);
    Serial.println("[AUDIO] Local 440Hz test tone finished.");
  }

  // השמעת משפט ברמקול ושחרור נקי של פיני השעון המשותפים בסיום
  bool speakText(const char *text, TickCallback onTick = nullptr) {
#if !ENABLE_AUDIO
    return false;
#else
    if (WiFi.status() != WL_CONNECTED || !text || strlen(text) == 0) return false;

    String clean = sanitizeForSpeech(text);
    Serial.printf("[AUDIO] Speaking: \"%s\"\n", clean.c_str());

    unsigned long t0 = millis();
    Audio *player = new Audio();
    player->setPinout(PIN_I2S_BCLK, PIN_I2S_WS, PIN_I2S_SPK_DIN);
    player->setVolume(AUDIO_VOLUME);

    bool started = player->connecttospeech(clean.c_str(), AUDIO_TTS_LANG);
    Serial.printf("[AUDIO] connecttospeech returned: %d\n", started ? 1 : 0);

    unsigned long loops = 0;
    if (started) {
      // נותנים עד 2 שניות פתיחה לפני שבודקים אם הניגון הסתיים
      while ((millis() - t0) < 15000) {
        player->loop();
        loops++;
        if (onTick) onTick();
        yield();
        if (!player->isRunning() && (millis() - t0) > 1200) break;
      }
    } else {
      Serial.println("[AUDIO] TTS stream failed to start.");
    }

    delete player;
    delay(50);
    Serial.printf("[AUDIO] Playback finished (%lu ms, loops=%lu)\n", millis() - t0, loops);
    return started;
#endif
  }
private:
  void writeWavHeader(uint8_t *h, uint32_t pcmBytes) {
    uint32_t fileSize = pcmBytes + 36;
    uint32_t sampleRate = AUDIO_SAMPLE_RATE;
    uint16_t channels = 1;
    uint16_t bitsPerSample = 16;
    uint32_t byteRate = sampleRate * channels * (bitsPerSample / 8);
    uint16_t blockAlign = channels * (bitsPerSample / 8);

    memcpy(h + 0,  "RIFF", 4);
    memcpy(h + 4,  &fileSize, 4);
    memcpy(h + 8,  "WAVE", 4);
    memcpy(h + 12, "fmt ", 4);
    uint32_t sub1 = 16;
    uint16_t audioFmt = 1;
    memcpy(h + 16, &sub1, 4);
    memcpy(h + 20, &audioFmt, 2);
    memcpy(h + 22, &channels, 2);
    memcpy(h + 24, &sampleRate, 4);
    memcpy(h + 28, &byteRate, 4);
    memcpy(h + 32, &blockAlign, 2);
    memcpy(h + 34, &bitsPerSample, 2);
    memcpy(h + 36, "data", 4);
    memcpy(h + 40, &pcmBytes, 4);
  }

  uint8_t *recordWavToPsram(size_t &outWavSize, TickCallback onTick) {
    const uint32_t totalSamples = AUDIO_SAMPLE_RATE * AUDIO_RECORD_SEC;
    const uint32_t pcmBytes = totalSamples * sizeof(int16_t);
    outWavSize = 44 + pcmBytes;

    uint8_t *wavBuf = (uint8_t *)ps_malloc(outWavSize);
    if (!wavBuf) {
      Serial.println("[AUDIO] ERROR: ps_malloc failed for WAV buffer.");
      return nullptr;
    }
    writeWavHeader(wavBuf, pcmBytes);

    I2SClass mic;
    mic.setPins(PIN_I2S_BCLK, PIN_I2S_WS, -1, PIN_I2S_MIC_SD);
    if (!mic.begin(I2S_MODE_STD, AUDIO_SAMPLE_RATE, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO)) {
      Serial.println("[AUDIO] ERROR: Mic I2S begin failed.");
      free(wavBuf);
      return nullptr;
    }

    int32_t rawChunk[256];
    for (int w = 0; w < 10; w++) {
      mic.readBytes((char *)rawChunk, sizeof(rawChunk));
    }

    Serial.println("[AUDIO] Listening now...");
    int16_t *pcmOut = (int16_t *)(wavBuf + 44);
    uint32_t written = 0;
    int32_t peak = 0;

    while (written < totalSamples) {
      size_t gotBytes = mic.readBytes((char *)rawChunk, sizeof(rawChunk));
      size_t gotSamples = gotBytes / sizeof(int32_t);
      for (size_t i = 0; i < gotSamples && written < totalSamples; i++) {
        int32_t s = rawChunk[i] >> 14;
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        int32_t absVal = (s < 0) ? -s : s;
        if (absVal > peak) peak = absVal;
        pcmOut[written++] = (int16_t)s;
      }
      if (onTick) onTick();
    }

    mic.end();
    delay(20);
    Serial.printf("[AUDIO] Mic peak amplitude: %ld\n", (long)peak);
    return wavBuf;
  }

  bool sendAudioToAI(uint8_t *wavBuf, size_t wavSize, String &outReply, RobotMood &outMood) {
    size_t b64Cap = ((wavSize + 2) / 3) * 4 + 4;
    unsigned char *b64Buf = (unsigned char *)ps_malloc(b64Cap);
    if (!b64Buf) {
      free(wavBuf);
      Serial.println("[AUDIO] ERROR: ps_malloc failed for Base64.");
      return false;
    }

    size_t b64Len = 0;
    int rc = mbedtls_base64_encode(b64Buf, b64Cap, &b64Len, wavBuf, wavSize);
    free(wavBuf);
    if (rc != 0) {
      free(b64Buf);
      Serial.printf("[AUDIO] Base64 encode error: %d\n", rc);
      return false;
    }

    const char *prefix =
      "{\"contents\":[{\"parts\":[{\"text\":"
      "\"You are a warm companion robot. Listen to the user audio and reply in English "
      "in one short supportive sentence (max 16 words). Start with exactly one tag: "
      "[CALM] if stressed or sad, [HAPPY] if joyful or positive, or [IDLE] otherwise. "
      "No markdown or emojis.\"},"
      "{\"inline_data\":{\"mime_type\":\"audio/wav\",\"data\":\"";
    const char *suffix = "\"}}]}]}";

    size_t prefixLen = strlen(prefix);
    size_t suffixLen = strlen(suffix);
    size_t bodyLen = prefixLen + b64Len + suffixLen;

    char *jsonBody = (char *)ps_malloc(bodyLen + 1);
    if (!jsonBody) {
      free(b64Buf);
      Serial.println("[AUDIO] ERROR: ps_malloc failed for JSON body.");
      return false;
    }

    memcpy(jsonBody, prefix, prefixLen);
    memcpy(jsonBody + prefixLen, b64Buf, b64Len);
    memcpy(jsonBody + prefixLen + b64Len, suffix, suffixLen);
    jsonBody[bodyLen] = '\0';
    free(b64Buf);

    String apiKey = String(GEMINI_API_KEY);
    apiKey.trim();
    String url = String("https://generativelanguage.googleapis.com/v1beta/models/")
                 + GEMINI_MODEL + ":generateContent";
    String responseStr;
    int httpCode = -1;

    for (int attempt = 1; attempt <= 3; attempt++) {
      WiFiClientSecure client;
      client.setInsecure();
      client.setHandshakeTimeout(15);

      HTTPClient http;
      http.setConnectTimeout(15000);
      http.setTimeout(20000);

      if (http.begin(client, url)) {
        http.addHeader("Content-Type", "application/json");
        http.addHeader("X-goog-api-key", apiKey);
        httpCode = http.POST((uint8_t *)jsonBody, bodyLen);
        if (httpCode > 0) {
          responseStr = http.getString();
        }
        http.end();
      }
      Serial.printf("[AUDIO] AI attempt %d/3 -> HTTP %d\n", attempt, httpCode);
      if (httpCode == 200) break;
      if ((httpCode == 503 || httpCode < 0) && attempt < 3) {
        delay(2000);
      } else {
        break;
      }
    }

    free(jsonBody);

    if (httpCode != 200) {
      Serial.println("[AUDIO] AI error body: " + responseStr.substring(0, 220));
      return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, responseStr) != DeserializationError::Ok) {
      Serial.println("[AUDIO] JSON parse failed.");
      return false;
    }

    const char *raw = doc["candidates"][0]["content"]["parts"][0]["text"];
    if (!raw) {
      Serial.println("[AUDIO] No text field in AI response.");
      return false;
    }

    String text = String(raw);
    text.trim();
    outMood = MOOD_IDLE;

    if (text.startsWith("[CALM]")) {
      outMood = MOOD_CALM;
      text = text.substring(6);
    } else if (text.startsWith("[HAPPY]")) {
      outMood = MOOD_HAPPY;
      text = text.substring(7);
    } else if (text.startsWith("[IDLE]")) {
      outMood = MOOD_IDLE;
      text = text.substring(6);
    }
    text.trim();
    outReply = text;
    return outReply.length() > 0;
  }

  String sanitizeForSpeech(const char *raw) {
    String s(raw);
    s.replace("\n", " ");
    s.replace("\r", " ");
    s.replace("*", "");
    s.replace("\"", "");
    s.trim();
    if (s.length() > 140) s = s.substring(0, 140);
    return s;
  }
};
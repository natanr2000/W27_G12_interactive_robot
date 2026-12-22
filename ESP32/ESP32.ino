#include <math.h>
#include "parameters.h"
#include "SECRETS.h"
#include "EyesModule.h"
#include "MotionModule.h"
#include "SensorsModule.h"
#include "CloudModule.h"
#include "AudioModule.h"
#include "RadarModule.h"

EyesModule eyes;
MotionModule motion;
SensorsModule sensors;
CloudModule cloud;
AudioModule audio;
RadarModule radar;

RobotConfig robotCfg;
RobotMood currentMood = MOOD_IDLE;
String lastError = "";

void applyConfig() {
  if (cloud.fetchConfig(robotCfg)) {
    sensors.setCalibration(robotCfg.irThreshold, robotCfg.calmTriggerBpm, robotCfg.cooldownMs);
  }
}

void serviceBackground() {
  eyes.update();
  motion.update();
}

void onRecordingFinished() {
  Serial.println("[MAIN] Recording done -> switching to THINKING mood...");
  eyes.setMood(MOOD_THINKING);
  currentMood = MOOD_THINKING;
  motion.playGesture(MOOD_THINKING);
}

const char *moodToString(RobotMood mood) {
  switch (mood) {
    case MOOD_LISTENING: return "LISTENING";
    case MOOD_THINKING:  return "THINKING";
    case MOOD_CALM:      return "CALM";
    case MOOD_HAPPY:     return "HAPPY";
    case MOOD_ALERT:     return "ALERT";
    default:             return "IDLE";
  }
}

void triggerBehavior(RobotMood mood, const char *eventName, const char *detail, const char *spokenLine = nullptr) {
  Serial.printf("[MAIN] Behavior -> %s (%s: %s)\n", moodToString(mood), eventName, detail);
  eyes.setMood(mood);
  currentMood = mood;
  motion.playGesture(mood);
  cloud.updateStatus(moodToString(mood), sensors.getAvgBpm());
  cloud.logEvent(eventName, detail, sensors.getAvgBpm());

  if (spokenLine && strlen(spokenLine) > 0) {
    if (cloud.isConnected()) {
      audio.speakText(spokenLine, serviceBackground);
    } else if (mood == MOOD_CALM) {
      audio.playOfflineCalmMelody(serviceBackground);
    }
  }
  radar.flush();
}

void handleOfflineCalm(const char *reason) {
  Serial.printf("[MAIN] Running OFFLINE Calming Routine (%s)\n", reason);
  eyes.setMood(MOOD_CALM);
  currentMood = MOOD_CALM;
  motion.playGesture(MOOD_CALM);
  audio.playOfflineCalmMelody(serviceBackground);
  if (cloud.isConnected()) {
    cloud.updateStatus("CALM", sensors.getAvgBpm());
    cloud.logEvent("CALM_ROUTINE", reason, sensors.getAvgBpm());
  }
  radar.flush();
}

void handleVoiceInteraction() {
  if (!cloud.isConnected()) {
    handleOfflineCalm("Offline mode calming fallback");
    return;
  }

  unsigned long tStart = millis();
  eyes.setMood(MOOD_LISTENING);
  currentMood = MOOD_LISTENING;
  motion.playGesture(MOOD_LISTENING);
  cloud.updateStatus("LISTENING", sensors.getAvgBpm());

  String replyText;
  RobotMood replyMood = MOOD_IDLE;
  if (audio.runVoiceTurn(replyText, replyMood, serviceBackground, onRecordingFinished)) {
    eyes.setMood(replyMood);
    currentMood = replyMood;
    motion.playGesture(replyMood);
    cloud.updateStatus(moodToString(replyMood), sensors.getAvgBpm());
    cloud.logEvent("VOICE_REPLY", replyText.c_str(), sensors.getAvgBpm());

    audio.speakText(replyText.c_str(), serviceBackground);
    Serial.printf("[MAIN] Full voice interaction completed in %lu ms\n", millis() - tStart);
  } else {
    eyes.setMood(MOOD_IDLE);
    currentMood = MOOD_IDLE;
    lastError = "Voice turn failed";
    cloud.logEvent("VOICE_ERROR", "Voice turn failed");
  }
  radar.flush();
}

void handleEmergency(const char *sourceDetail = "Long button press") {
  unsigned long t0 = millis();
  Serial.println("[MAIN] EMERGENCY -> sending caregiver alert immediately!");
  eyes.setMood(MOOD_ALERT);
  currentMood = MOOD_ALERT;
  motion.playGesture(MOOD_ALERT);

  bool sent = cloud.sendEmergencyAlert("EMERGENCY ALERT: User requested immediate assistance!");
  Serial.printf("[MAIN] Emergency alert latency: %lu ms (sent=%d)\n", millis() - t0, sent ? 1 : 0);
  if (!sent) lastError = "Telegram alert failed";

  cloud.updateStatus("ALERT", sensors.getAvgBpm());
  cloud.logEvent("EMERGENCY", sourceDetail, sensors.getAvgBpm());

  if (cloud.isConnected()) {
    audio.speakText("Help alert sent to your caregiver.", serviceBackground);
  } else {
    audio.playOfflineAlertBeeps(serviceBackground);
  }
  radar.flush();
}

void handleBpmEmergency(int bpm) {
  unsigned long t0 = millis();
  eyes.setMood(MOOD_ALERT);
  currentMood = MOOD_ALERT;
  motion.playGesture(MOOD_ALERT);

  char tg[96];
  snprintf(tg, sizeof(tg), "HEART RATE ALERT: %d BPM detected. Please check on the user.", bpm);
  bool sent = cloud.sendEmergencyAlert(tg);
  Serial.printf("[MAIN] BPM Emergency alert latency: %lu ms (sent=%d)\n", millis() - t0, sent ? 1 : 0);
  if (!sent) lastError = "Telegram alert failed";

  char msg[64];
  snprintf(msg, sizeof(msg), "Extreme heart rate: %d BPM", bpm);
  cloud.updateStatus("ALERT", bpm);
  cloud.logEvent("HR_EMERGENCY", msg, bpm);

  if (cloud.isConnected()) {
    audio.speakText("Your heart rate is very high. I am letting your caregiver know. Breathe slowly with me.", serviceBackground);
  } else {
    audio.playOfflineCalmMelody(serviceBackground);
  }
  radar.flush();
}

void uploadDiagnostics() {
  DynamicJsonDocument doc(1024);
  doc["state"] = moodToString(currentMood);
  doc["hr_ready"] = sensors.isHeartRateReady();
  doc["finger"] = sensors.isFingerPresent();
  doc["ir"] = sensors.getLastIR();
  doc["avg_bpm"] = sensors.getAvgBpm();
  doc["beats"] = sensors.getBeatCount();
  doc["button"] = sensors.isButtonPressed();
  doc["radar_ready"] = radar.isReady();
  doc["radar_dist_cm"] = (int)roundf(radar.getLastDistanceCm());
  doc["diag_mode"] = robotCfg.diagMode;
  doc["last_error"] = lastError;

  JsonObject cal = doc.createNestedObject("calibration");
  cal["ir_threshold"] = robotCfg.irThreshold;
  cal["calm_trigger_bpm"] = robotCfg.calmTriggerBpm;
  cal["emergency_bpm"] = robotCfg.emergencyBpm;
  cal["hr_emergency_enabled"] = robotCfg.hrEmergencyEnabled;
  cal["cooldown_s"] = robotCfg.cooldownMs / 1000;

  JsonObject mods = doc.createNestedObject("modules");
  mods["eyes"] = (bool)ENABLE_EYES;
  mods["motion"] = (bool)ENABLE_MOTION;
  mods["heart_rate"] = (bool)ENABLE_HEART_RATE;
  mods["audio"] = (bool)ENABLE_AUDIO;
  mods["radar"] = (bool)ENABLE_RADAR;

  cloud.updateDiagnostics(doc);
}

void handleSerialCommands() {
  if (!Serial.available()) return;
  char c = Serial.read();
  if (c == 'v') {
    handleVoiceInteraction();
  } else if (c == 'c') {
    triggerBehavior(MOOD_CALM, "CALM_ROUTINE", "Serial test",
                    "Let us breathe slowly together. Inhale deeply, and exhale gently.");
  } else if (c == 'h') {
    triggerBehavior(MOOD_HAPPY, "ENCOURAGEMENT", "Serial test",
                    "You are doing great today. Keep going, I am proud of you!");
  } else if (c == 'p') {
    triggerBehavior(MOOD_HAPPY, "PRESENCE_MOCK", "Simulated presence",
                    "Hello there! Good to see you. Press my button if you want to chat.");
  } else if (c == 'e') {
    handleEmergency("Serial emergency test");
  } else if (c == 'o') {
    handleOfflineCalm("Offline breathing demo");
  } else if (c == 'd') {
    uploadDiagnostics();
  } else if (c == 'r') {
    audio.clearHistory();
  } else if (c == 'm') {
    motion.runTestSweep();
  } else if (c == 't') {
    audio.playTestTone();
  } else if (c == 'i') {
    triggerBehavior(MOOD_IDLE, "IDLE", "Reset to idle");
  }
}

void setup() {
  Serial.begin(115200);
  delay(800);
  Serial.println("\n=== Companion Robot POC v2 - Merged Firmware ===");
  Serial.println("Keys: [v]oice [c]alm [h]appy [p]resence [e]mergency [o]ffline [d]iag [r]eset-mem [m]otors [t]one [i]dle");

  eyes.begin();
  motion.begin();
  sensors.begin();
  audio.begin();
  radar.begin();

  if (cloud.begin()) {
    applyConfig();
    cloud.updateStatus("IDLE", 0);
    cloud.logEvent("SYSTEM_BOOT", "POC v2 firmware started");
    if (!sensors.isHeartRateReady() && ENABLE_HEART_RATE) {
      lastError = "Heart-rate sensor not detected";
      cloud.logEvent("SENSOR_ERROR", "Heart-rate sensor not detected");
    }
    uploadDiagnostics();
  }
}

void loop() {
  static unsigned long lastHrPrintMs = 0;
  static unsigned long lastHrCloudMs = 0;
  static unsigned long lastDiagMs = 0;

  serviceBackground();
  handleSerialCommands();

  ButtonEvent btn = sensors.readButton();
  if (btn == BTN_SHORT_PRESS) {
    handleVoiceInteraction();
  } else if (btn == BTN_LONG_PRESS) {
    handleEmergency("Long button press");
  }

  bool hrTriggered = sensors.updateHeartRate();
  unsigned long now = millis();

  if (sensors.isFingerPresent()) {
    if (now - lastHrPrintMs >= 1000) {
      lastHrPrintMs = now;
      Serial.printf("[HR] Finger ON | IR=%ld | AvgBPM=%d (beats=%u)\n",
                    sensors.getLastIR(), sensors.getAvgBpm(), sensors.getBeatCount());
    }
    if (sensors.getAvgBpm() > 0 && (now - lastHrCloudMs >= BPM_HISTORY_INTERVAL_MS)) {
      lastHrCloudMs = now;
      cloud.updateStatus("MEASURING", sensors.getAvgBpm());
      cloud.logBpm(sensors.getAvgBpm(), moodToString(currentMood));
    }
  }

  if (hrTriggered) {
    int bpm = sensors.getAvgBpm();
    if (robotCfg.hrEmergencyEnabled && bpm >= robotCfg.emergencyBpm) {
      handleBpmEmergency(bpm);
    } else {
      char msg[48];
      snprintf(msg, sizeof(msg), "Elevated heart rate: %d BPM", bpm);
      triggerBehavior(MOOD_CALM, "HR_CALM_TRIGGER", msg,
                      "I noticed your heart rate is elevated. Let us take a slow calming breath together.");
    }
  }

  bool allowRadarTrigger = (currentMood == MOOD_IDLE && !sensors.isFingerPresent());
  if (radar.update(RADAR_COOLDOWN_SEC, allowRadarTrigger)) {
    char msg[64];
    snprintf(msg, sizeof(msg), "Person detected at %.0f cm", radar.getLastDistanceCm());
    const char *greeting = RADAR_SPEAK_ON_TRIGGER
      ? "Hello! I noticed you are here. Press my button if you want to chat."
      : nullptr;
    triggerBehavior(MOOD_HAPPY, "PRESENCE_RADAR", msg, greeting);
  }

  if (!sensors.isFingerPresent()) {
    unsigned long diagEvery = robotCfg.diagMode ? DIAG_FAST_INTERVAL_MS : DIAG_INTERVAL_MS;
    if (now - lastDiagMs >= diagEvery) {
      lastDiagMs = now;
      uploadDiagnostics();
    }

    String remoteCmd;
    if (cloud.pollCommand(remoteCmd)) {
      if (remoteCmd == "CALM") {
        triggerBehavior(MOOD_CALM, "REMOTE_CALM", "Triggered from dashboard",
                        "Starting a calming break. Breathe in slowly, and relax your shoulders.");
      } else if (remoteCmd == "HAPPY") {
        triggerBehavior(MOOD_HAPPY, "REMOTE_HAPPY", "Triggered from dashboard",
                        "You are doing awesome today! Keep shining!");
      } else if (remoteCmd == "PRESENCE") {
        triggerBehavior(MOOD_HAPPY, "PRESENCE_MOCK", "Simulated presence from dashboard",
                        "Hi! I noticed you are here. Would you like to talk?");
      } else if (remoteCmd == "ALERT") {
        handleEmergency("Triggered from dashboard");
      } else if (remoteCmd == "IDLE") {
        triggerBehavior(MOOD_IDLE, "REMOTE_IDLE", "Reset from dashboard");
      } else if (remoteCmd == "RELOAD_CONFIG") {
        applyConfig();
        cloud.logEvent("CONFIG_RELOADED", "Settings updated from admin page");
        uploadDiagnostics();
      } else if (remoteCmd == "DIAG_SNAPSHOT") {
        uploadDiagnostics();
      } else if (remoteCmd == "TEST_TONE") {
        audio.playTestTone();
        cloud.logEvent("DIAG_TEST", "Speaker test tone");
      } else if (remoteCmd == "TEST_MOTION") {
        motion.runTestSweep();
        cloud.logEvent("DIAG_TEST", "Servo sweep test");
      }
    }
  }
}
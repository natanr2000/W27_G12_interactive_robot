#include "config.h"
#include "secrets.h"
#include "EyesModule.h"
#include "MotionModule.h"
#include "SensorsModule.h"
#include "CloudModule.h"
#include "AudioModule.h"

EyesModule eyes;
MotionModule motion;
SensorsModule sensors;
CloudModule cloud;
AudioModule audio;

void serviceBackground() {
  eyes.update();
  motion.update();
}

const char *moodToString(RobotMood mood) {
  switch (mood) {
    case MOOD_LISTENING: return "LISTENING";
    case MOOD_CALM:      return "CALM";
    case MOOD_HAPPY:     return "HAPPY";
    case MOOD_ALERT:     return "ALERT";
    default:             return "IDLE";
  }
}

void triggerBehavior(RobotMood mood, const char *eventName, const char *detail, const char *spokenLine = nullptr) {
  Serial.printf("[MAIN] Behavior -> %s (%s: %s)\n", moodToString(mood), eventName, detail);
  eyes.setMood(mood);
  motion.playGesture(mood);
  cloud.updateStatus(moodToString(mood), sensors.getAvgBpm());
  cloud.logEvent(eventName, detail);

  if (spokenLine && strlen(spokenLine) > 0) {
    audio.speakText(spokenLine, serviceBackground);
  }
}

void handleVoiceInteraction() {
  unsigned long tStart = millis();
  eyes.setMood(MOOD_LISTENING);
  motion.playGesture(MOOD_LISTENING);
  cloud.updateStatus("LISTENING", sensors.getAvgBpm());

  String replyText;
  RobotMood replyMood = MOOD_IDLE;
  if (audio.runVoiceTurn(replyText, replyMood, serviceBackground)) {
    eyes.setMood(replyMood);
    motion.playGesture(replyMood);
    cloud.updateStatus(moodToString(replyMood), sensors.getAvgBpm());
    cloud.logEvent("VOICE_REPLY", replyText.c_str());

    audio.speakText(replyText.c_str(), serviceBackground);
    Serial.printf("[MAIN] Full voice interaction completed in %lu ms\n", millis() - tStart);
  } else {
    eyes.setMood(MOOD_IDLE);
    cloud.logEvent("VOICE_ERROR", "Voice turn failed");
  }
}

void handleEmergency() {
  triggerBehavior(
    MOOD_ALERT,
    "EMERGENCY",
    "Long button press",
    "Help alert sent to your caregiver."
  );
  cloud.sendEmergencyAlert("EMERGENCY ALERT: User requested immediate assistance!");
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
    handleEmergency();
  } else if (c == 'i') {
    triggerBehavior(MOOD_IDLE, "IDLE", "Reset to idle");
  } else if (c == 'm') motion.runTestSweep();
    else if (c == 't') audio.playTestTone();
}

void setup() {
  Serial.begin(115200);
  delay(800);
  Serial.println("\n=== Companion Robot POC - Full Firmware Boot ===");
  Serial.println("Serial keys: [v]oice [c]alm [h]appy [p]resence [e]mergency [i]dle");

  eyes.begin();
  motion.begin();
  sensors.begin();
  audio.begin();

  if (cloud.begin()) {
    cloud.updateStatus("IDLE", 0);
    cloud.logEvent("SYSTEM_BOOT", "Full POC firmware started");
  }
}

void loop() {
  static unsigned long lastHrPrintMs = 0;
  static unsigned long lastHrCloudMs = 0;

  serviceBackground();
  handleSerialCommands();

  // 1. כפתור: קצר = שיחה קולית, ארוך = חירום
  ButtonEvent btn = sensors.readButton();
  if (btn == BTN_SHORT_PRESS) {
    handleVoiceInteraction();
  } else if (btn == BTN_LONG_PRESS) {
    handleEmergency();
  }

  // 2. חיישן דופק -> דגימה רציפה, הדפסה למוניטור, עדכון לאתר ושגרת הרגעה
  bool hrTriggered = sensors.updateHeartRate();
  unsigned long now = millis();

  if (sensors.isFingerPresent()) {
    if (now - lastHrPrintMs >= 1000) {
      lastHrPrintMs = now;
      Serial.printf("[HR] Finger ON | IR=%ld | AvgBPM=%d (beats=%u)\n",
                    sensors.getLastIR(), sensors.getAvgBpm(), sensors.getBeatCount());
    }
    // עדכון הדופק באתר כל 6 שניות אחרי שיש קריאה (כדי לא לקטוע את הדגימה)
    if (sensors.getAvgBpm() > 0 && (now - lastHrCloudMs >= 6000)) {
      lastHrCloudMs = now;
      cloud.updateStatus("MEASURING", sensors.getAvgBpm());
    }
  }

  if (hrTriggered) {
    char msg[48];
    snprintf(msg, sizeof(msg), "Elevated heart rate: %d BPM", sensors.getAvgBpm());
    triggerBehavior(MOOD_CALM, "HR_CALM_TRIGGER", msg,
                    "I noticed your heart rate is elevated. Let us take a slow calming breath together.");
  }

  // 3. פקודות מאתר הניהול (רק כשאין אצבע בחיישן הדופק כדי לא לשבש דגימה)
  if (!sensors.isFingerPresent()) {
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
        handleEmergency();
      } else if (remoteCmd == "IDLE") {
        triggerBehavior(MOOD_IDLE, "REMOTE_IDLE", "Reset from dashboard");
      }
    }
  }
}
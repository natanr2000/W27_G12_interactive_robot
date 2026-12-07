const int BUTTON_PIN = 18;
const unsigned long DEBOUNCE_MS = 50;
const unsigned long LONG_PRESS_MS = 1500;

int lastRawState = HIGH;
int stableState = HIGH;
unsigned long lastChangeTime = 0;
unsigned long pressStartTime = 0;
bool longPressReported = false;

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  delay(500);
  Serial.println("Push Button Unit Test Ready (GPIO 18)");
}

void loop() {
  int rawState = digitalRead(BUTTON_PIN);

  if (rawState != lastRawState) {
    lastChangeTime = millis();
    lastRawState = rawState;
  }

  if ((millis() - lastChangeTime) > DEBOUNCE_MS) {
    if (rawState != stableState) {
      stableState = rawState;

      if (stableState == LOW) {
        pressStartTime = millis();
        longPressReported = false;
        Serial.println("Button PRESSED");
      } else {
        unsigned long duration = millis() - pressStartTime;
        if (!longPressReported) {
          Serial.print("SHORT PRESS detected (");
          Serial.print(duration);
          Serial.println(" ms)");
        }
        Serial.println("Button RELEASED");
      }
    }
  }

  if (stableState == LOW && !longPressReported && (millis() - pressStartTime >= LONG_PRESS_MS)) {
    longPressReported = true;
    Serial.println("LONG PRESS detected (>= 1500 ms)");
  }
}
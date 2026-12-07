#include <ESP32Servo.h>

const int SERVO_PIN = 13;
Servo headServo;

void setup() {
  Serial.begin(115200);
  delay(500);

  headServo.setPeriodHertz(50);
  headServo.attach(SERVO_PIN, 500, 2400);

  Serial.println("SG90 Servo Unit Test Ready (GPIO 13)");
  headServo.write(90);
  Serial.println("Centered at 90 deg");
  delay(1000);
}

void loop() {
  Serial.println("Moving to 0 deg");
  headServo.write(0);
  delay(1200);

  Serial.println("Moving to 90 deg");
  headServo.write(90);
  delay(1200);

  Serial.println("Moving to 180 deg");
  headServo.write(180);
  delay(1200);

  Serial.println("Returning to 90 deg");
  headServo.write(90);
  delay(1200);

  Serial.println("Smooth sweep: 60 deg to 120 deg");
  for (int pos = 60; pos <= 120; pos++) {
    headServo.write(pos);
    delay(25);
  }
  for (int pos = 120; pos >= 60; pos--) {
    headServo.write(pos);
    delay(25);
  }

  headServo.write(90);
  Serial.println("Cycle complete. Waiting 2s...");
  delay(2000);
}
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver();

#define SERVO_FREQ 50 

// Pulse range for MG995 (Adjust if servos hit physical limits)
#define SERVO_MIN_PULSE  150  // 0 degrees
#define SERVO_MAX_PULSE  600  // 180 degrees

// Speed control: higher is slower
int sweepDelay = 10; 

void setup() {
  Serial.begin(115200);
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);
  delay(10);
}

void loop() {
  // --- Move from 0 to 180 degrees ---
  Serial.println("Sweeping 0 to 180...");
  for (int pulse = SERVO_MIN_PULSE; pulse <= SERVO_MAX_PULSE; pulse++) {
    for (int n = 0; n < 16; n++) {
      pwm.setPWM(n, 0, pulse);
    }
    delay(sweepDelay); // Small delay controls the speed
  }

  delay(500); // Pause at 180

  // --- Move from 180 to 0 degrees ---
  Serial.println("Sweeping 180 to 0...");
  for (int pulse = SERVO_MAX_PULSE; pulse >= SERVO_MIN_PULSE; pulse--) {
    for (int n = 0; n < 16; n++) {
      pwm.setPWM(n, 0, pulse);
    }
    delay(sweepDelay); // Small delay controls the speed
  }

  delay(500); // Pause at 0
}

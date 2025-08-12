/* Robo Soccer - Bluetooth controlled (Arduino UNO)
   Controls two DC motors via L298N and a kicker servo.
   Bluetooth commands (single letters):
     F - forward
     B - backward
     L - turn left
     R - turn right
     S - stop
     K - kick (servo action)
     0..9 - set speed level (0=stop .. 9=max)
   Uses SoftwareSerial for HC-05 on pins 10(RX), 11(TX)
*/

#include <Arduino.h>
#include <Servo.h>
#include <SoftwareSerial.h>

// Bluetooth serial pins
#define BT_RX_PIN 10 // Arduino receives on this pin (connect HC-05 TX)
#define BT_TX_PIN 11 // Arduino transmits on this pin (connect HC-05 RX)
SoftwareSerial btSerial(BT_RX_PIN, BT_TX_PIN);

// Motor A (left) pins
const uint8_t ENA = 5;   // PWM
const uint8_t IN1 = 2;
const uint8_t IN2 = 3;

// Motor B (right) pins
const uint8_t ENB = 6;   // PWM
const uint8_t IN3 = 4;
const uint8_t IN4 = 7;

// Servo
const uint8_t KICKER_PIN = 9;
Servo kicker;

// Speed control
int speedLevel = 6; // 0..9 (default)
const int PWM_MIN = 0;
const int PWM_MAX = 255;

// Kicker positions
const int KICK_NEUTRAL = 90; // servo neutral
const int KICK_FIRE = 20;    // servo position to kick
const int KICK_BACK = 120;   // returned position
unsigned long kickDuration = 400; // ms to hold kick

// Debounce/timeout safety
unsigned long lastCmdTime = 0;
const unsigned long STOP_TIMEOUT = 1500; // ms, stop if no cmd

void setupMotorPins() {
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);
}

void stopMotors() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);
}

void setMotorAPWM(int pwm) {
  analogWrite(ENA, constrain(pwm, PWM_MIN, PWM_MAX));
}

void setMotorBPWM(int pwm) {
  analogWrite(ENB, constrain(pwm, PWM_MIN, PWM_MAX));
}

void forwardDrive(int pwm) {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  setMotorAPWM(pwm);
  setMotorBPWM(pwm);
}

void backwardDrive(int pwm) {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  setMotorAPWM(pwm);
  setMotorBPWM(pwm);
}

void turnLeft(int pwm) {
  // left motor slower or reverse, right motor forward
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH); // left backward (spin)
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);  // right forward
  setMotorAPWM(pwm * 0.6); // scale to make sharper/softer
  setMotorBPWM(pwm);
}

void turnRight(int pwm) {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);  // left forward
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH); // right backward (spin)
  setMotorAPWM(pwm);
  setMotorBPWM(pwm * 0.6);
}

int speedLevelToPWM(int level) {
  level = constrain(level, 0, 9);
  // Map 0..9 to PWM_MIN..PWM_MAX with a small deadband
  return map(level, 0, 9, 0, PWM_MAX);
}

void doKick() {
  // Simple kick: move servo to FIRE, wait, return
  kicker.write(KICK_FIRE);
  delay(kickDuration);
  kicker.write(KICK_BACK);
  delay(150);
  kicker.write(KICK_NEUTRAL);
}

void setup() {
  Serial.begin(9600);
  btSerial.begin(9600); // HC-05 default usually 9600
  setupMotorPins();

  kicker.attach(KICKER_PIN);
  kicker.write(KICK_NEUTRAL);

  stopMotors();

  Serial.println("RoboSoccer ready. Waiting Bluetooth commands...");
}

void loop() {
  // If there's incoming data via Bluetooth, read it char by char
  if (btSerial.available()) {
    char c = btSerial.read();
    c = toupper(c); // uppercase for consistency
    lastCmdTime = millis();

    if (c >= '0' && c <= '9') {
      // speed set command
      speedLevel = c - '0';
      int pwm = speedLevelToPWM(speedLevel);
      // apply current motion (if any) using new speed — for simplicity, stop
      // or you can store lastMotion and reapply it at new speed.
      // We'll just send a confirm message.
      btSerial.print("Speed set to ");
      btSerial.println(speedLevel);
      Serial.print("Speed -> ");
      Serial.println(speedLevel);
      // do not change movement immediately unless desired
    } else {
      int pwm = speedLevelToPWM(speedLevel);
      switch (c) {
        case 'F':
          forwardDrive(pwm);
          btSerial.println("Forward");
          Serial.println("Forward");
          break;
        case 'B':
          backwardDrive(pwm);
          btSerial.println("Backward");
          Serial.println("Backward");
          break;
        case 'L':
          turnLeft(pwm);
          btSerial.println("Left");
          Serial.println("Left");
          break;
        case 'R':
          turnRight(pwm);
          btSerial.println("Right");
          Serial.println("Right");
          break;
        case 'S':
          stopMotors();
          btSerial.println("Stop");
          Serial.println("Stop");
          break;
        case 'K':
          btSerial.println("Kick!");
          Serial.println("Kick!");
          doKick();
          break;
        default:
          // ignore unknown
          btSerial.print("Unknown:");
          btSerial.println(c);
          Serial.print("Unknown cmd: ");
          Serial.println(c);
      }
    }
  }

  // Safety: if no command received for STOP_TIMEOUT, stop motors
  if (millis() - lastCmdTime > STOP_TIMEOUT) {
    // Only stop if motors are running (optional optimization)
    stopMotors();
  }
}

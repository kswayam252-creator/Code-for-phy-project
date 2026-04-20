#include <SoftwareSerial.h>

// Bluetooth is on 2 and 3
SoftwareSerial BT_Serial(2, 3); // RX, TX

// Motor driver pins
#define enA 10
#define in1 9
#define in2 8
#define in3 7
#define in4 6
#define enB 5

// Sensors & Servo
#define servo A4
#define echo A2
#define trigger A3

// Line Follower IR Sensors (Bottom)
#define R_S A0
#define L_S A1

// === NEW: Object Follower IR Sensors (Mounted on sides of Ultrasonic) ===
#define Obj_R 11
#define Obj_L 12

// Variables
int distance_L, distance_F = 30, distance_R;
long distance;
int set = 20;

int bt_data;
int Speed = 130;
int mode = 0;

// === CALIBRATION VARIABLES ===
int turn_time = 500; 
int center_angle = 90; // Locks the servo straight

void setup() {
  // Bottom Line Sensors
  pinMode(R_S, INPUT);
  pinMode(L_S, INPUT);
  
  // Side Object Sensors
  pinMode(Obj_R, INPUT);
  pinMode(Obj_L, INPUT);
  
  pinMode(echo, INPUT);
  pinMode(trigger, OUTPUT);
  pinMode(enA, OUTPUT);
  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  pinMode(in3, OUTPUT);
  pinMode(in4, OUTPUT);
  pinMode(enB, OUTPUT);
  pinMode(servo, OUTPUT);

  Serial.begin(9600);
  BT_Serial.begin(9600);

  // Startup Servo Sweep (Centers it at the end)
  for (int angle = center_angle; angle <= 180; angle += 5) servoPulse(servo, angle);
  for (int angle = 180; angle >= 0; angle -= 5) servoPulse(servo, angle);
  for (int angle = 0; angle <= center_angle; angle += 5) servoPulse(servo, angle);
  delay(500);
}

void loop() {
  // Read Bluetooth data
  if (BT_Serial.available() > 0) {
    bt_data = BT_Serial.read();
    Serial.print("BT Data: ");
    Serial.println(bt_data);
    if (bt_data > 20) Speed = bt_data;
  }

  // Set modes based on Bluetooth input
  if (bt_data == 8) { mode = 0; Stop(); }
  else if (bt_data == 9) { mode = 1; Speed = 130; }
  else if (bt_data == 10) { mode = 2; Speed = 255; }
  else if (bt_data == 11) { mode = 3; Speed = 150; } // Trigger Mode 3

  // Apply Normal Speed for standard driving
  analogWrite(enA, Speed);
  analogWrite(enB, Speed);

  // === Mode 0: Manual Bluetooth Control ===
  if (mode == 0) {
    if (bt_data == 1) forword();
    else if (bt_data == 2) backword();
    else if (bt_data == 3) turnLeft();
    else if (bt_data == 4) turnRight();
    else if (bt_data == 5) Stop();
    else if (bt_data == 6) { turnLeft(); delay(turn_time); bt_data = 5; }
    else if (bt_data == 7) { turnRight(); delay(turn_time); bt_data = 5; }
  }

  // === Mode 1: Line Following Mode ===
  if (mode == 1) {
    if ((digitalRead(R_S) == 0) && (digitalRead(L_S) == 0)) forword();
    else if ((digitalRead(R_S) == 1) && (digitalRead(L_S) == 0)) turnRight();
    else if ((digitalRead(R_S) == 0) && (digitalRead(L_S) == 1)) turnLeft();
    else Stop();
  }

  // === Mode 2: Obstacle Avoidance Mode ===
  if (mode == 2) {
    distance_F = Ultrasonic_read();
    if (distance_F > set) {
      forword();
    } else {
      Check_side();
    }
  }

  // === Mode 3: Object Follower Mode ===
  if (mode == 3) {
    object_follower();
  }

  delay(10);
}

// ==========================================
// ========== HELPER FUNCTIONS ==============
// ==========================================

// --- Mode 3: Human Follower Logic ---
void object_follower() {
  // 1. Lock the servo straight ahead so mounted IR sensors point forward
  servoPulse(servo, center_angle);

  // 2. Read all 3 sensors
  int distance = Ultrasonic_read();
  int rightIR = digitalRead(Obj_R);
  int leftIR = digitalRead(Obj_L);

  // NOTE: IR sensor gives LOW when it sees a hand, HIGH when nothing is there.

  // If Right sensor sees hand, Turn Right
  if (rightIR == LOW && leftIR == HIGH) {
    analogWrite(enA, 255); analogWrite(enB, 255); // Max power to turn old motors
    turnRight();
  }
  // If Left sensor sees hand, Turn Left
  else if (leftIR == LOW && rightIR == HIGH) {
    analogWrite(enA, 255); analogWrite(enB, 255); // Max power to turn old motors
    turnLeft();
  }
  // If no side sensors see the hand, but Ultrasonic sees it between 10cm and 30cm -> Go Straight
  else if (distance >= 10 && distance <= 30) {
    analogWrite(enA, Speed); analogWrite(enB, Speed);
    forword();
  }
  // If hand is too close, or completely gone -> Stop
  else {
    Stop();
  }
}

// --- Servo Control ---
void servoPulse (int pin, int angle) {
  int pwm = (angle * 11) + 500;
  digitalWrite(pin, HIGH);
  delayMicroseconds(pwm);
  digitalWrite(pin, LOW);
  delay(50);
}

// --- Ultrasonic Sensor Read ---
long Ultrasonic_read() {
  digitalWrite(trigger, LOW);
  delayMicroseconds(2);
  digitalWrite(trigger, HIGH);
  delayMicroseconds(10);
  distance = pulseIn(echo, HIGH);
  return distance / 29 / 2;
}

// --- Obstacle Avoidance Scan Logic ---
void compareDistance() {
  analogWrite(enA, 255);
  analogWrite(enB, 255);

  if (distance_L > distance_R) {
    turnLeft();
    delay(turn_time); 
  }
  else if (distance_R > distance_L) {
    turnRight();
    delay(turn_time); 
  }
  else {
    backword();
    delay(400); 
    turnRight();
    delay(turn_time * 2); 
  }
  
  Stop();
  delay(200); 

  for(int i = 0; i < 3; i++) {
    servoPulse(servo, center_angle);
  }
  
  analogWrite(enA, Speed);
  analogWrite(enB, Speed);
}

void Check_side() {
  Stop();
  delay(100);
  
  // Sweep to 180 (Full Left)
  for (int angle = center_angle; angle <= 180; angle += 5) servoPulse(servo, angle);
  delay(300);
  distance_L = Ultrasonic_read();
  delay(100);
  
  // Sweep to 0 (Full Right)
  for (int angle = 180; angle >= 0; angle -= 5) servoPulse(servo, angle);
  delay(500);
  distance_R = Ultrasonic_read();
  delay(100);
  
  // Sweep back to 90 (Center)
  for (int angle = 0; angle <= center_angle; angle += 5) servoPulse(servo, angle);
  delay(300);
  
  compareDistance();
}

// --- Motor Movement Functions ---
void forword() {
  digitalWrite(in1, HIGH); digitalWrite(in2, LOW);
  digitalWrite(in3, LOW);  digitalWrite(in4, HIGH);
}

void backword() {
  digitalWrite(in1, LOW); digitalWrite(in2, HIGH);
  digitalWrite(in3, HIGH); digitalWrite(in4, LOW);
}

void turnRight() {
  digitalWrite(in1, LOW); digitalWrite(in2, HIGH);
  digitalWrite(in3, LOW); digitalWrite(in4, HIGH);
}

void turnLeft() {
  digitalWrite(in1, HIGH); digitalWrite(in2, LOW);
  digitalWrite(in3, HIGH); digitalWrite(in4, LOW);
}

void Stop() {
  digitalWrite(in1, LOW); digitalWrite(in2, LOW);
  digitalWrite(in3, LOW); digitalWrite(in4, LOW);
}

#include "RoverFunctions.h"

#define ENA 13   // PWM pin
#define ENA2 25   // PWM pin
#define RP5 34

int volatile Movement = 0;
bool isAPActive = false;

void setup() {
  Serial.begin(115200);

  initPins();

  StateMachine();

  if (isAPActive == true) {APESP32();}


  LSRRFS();
}

void loop() {

//  if (Serial.available() > 0) {
//    String myString = Serial.readStringUntil('\n');
//    Movement = myString.toInt();
//    Serial.print("Received command: ");
//    Serial.println(Movement);

StateMachine();

if (isAPActive) sensorWS();

switch(Movement) {

  case 1:
    moveMotors(HIGH, LOW, HIGH, LOW, 255);
  break;

  case 2:
    moveMotors(LOW, HIGH, LOW, HIGH, 255);
  break;

  case 3:
    moveMotors(LOW, HIGH, HIGH, LOW, 255);
  break;

  case 4:
    moveMotors(HIGH, LOW, LOW, HIGH, 255);
  break;

  default:
    moveMotors(LOW, LOW, LOW, LOW, 0); // speed (0–255)
  break;
  }
}



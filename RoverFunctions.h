#ifndef RoverFunctions_H
#define RoverFunctions_H

#include <HardwareSerial.h>

void moveMotors(int p1, int p2, int p3, int p4, int speed);

void initPins();

void APESP32();

void LSRRFS();

void sensorWS();

void StateMachine();

extern volatile int Movement;

extern bool isAPActive;

extern HardwareSerial mySerial;

#endif
#ifndef FAN_CONTROL_H
#define FAN_CONTROL_H

#include <Arduino.h>

// Функции управления вентилятором
void setupFanControl();
void setFanPower(int power); // 0-100%
int getFanPower();
void zeroCrossISR();
void controlFan();
void fanControlTask(void *parameter);  // ДОБАВЬТЕ ЭТУ СТРОКУ
void fanDiagnostics();

#endif
// pump_control.h
#ifndef PUMP_CONTROL_H
#define PUMP_CONTROL_H

#include <Arduino.h>
#include <driver/ledc.h>

// Функции управления ШИМ
void setupPWM();
void setPWM(int value);

// Функции управления помпой
int getPompPower();
void setupPumpControl();
void pumpControlTask(void *parameter);
void startPumpTest();
void stopPumpTest();
bool isTestRunning();

#endif
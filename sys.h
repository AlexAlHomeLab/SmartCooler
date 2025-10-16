#ifndef SYSTEM_INFO_H
#define SYSTEM_INFO_H

#include <Arduino.h>

// Функции системной информации
void getMemoryInfo();
void getTaskInfo();
void initTemperatureSensor();  // ДОБАВИТЬ ЭТУ СТРОКУ
float getTemperature();
void showCPUInfo();
void rebootSystem();  // ДОБАВЛЯЕМ ФУНКЦИЮ ПЕРЕЗАГРУЗКИ

#endif
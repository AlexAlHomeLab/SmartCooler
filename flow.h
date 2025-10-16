#ifndef FLOW_SENSOR_H
#define FLOW_SENSOR_H

#include <Arduino.h>

// Функции датчика потока
void IRAM_ATTR flowSensorISR();
bool hasFlowPulses(uint32_t previousCount);
float calculateFlowRate(uint32_t measurementTimeMs, uint32_t pulseCountDuringMeasurement);
void createProportionalTable();
void saveTestCounter();
void saveDataArray();
void saveProportionalTable();

#endif
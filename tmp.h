#ifndef TEMPERATURE_MONITOR_H
#define TEMPERATURE_MONITOR_H

#include <Arduino.h>

// Функции мониторинга температуры
void setupTemperatureMonitor();
void temperatureMonitorTask(void *parameter);
float getTemperatureById(const String& sensorId);
float getTemperatureByName(const String& sensorName);
void printAllTemperatures();
void loadSensorNamesFromFile();
bool saveSensorNamesToFile();
void printUnassignedNames();
bool assignNameToSensor(const String& name, int sensorIndex);
void startAssignMode();
bool processAssignModeCommand(const String& command);
bool isAssignModeActive();
int getSensorIndexByName(const String& name);
int getSensorIndexById(const String& id);
void setLogTempEnabled(bool enabled);
bool isLogTempEnabled();
void printTemperatureLog();

#endif
// Создаем новый файл temperature_sensors.h
#ifndef TEMPERATURE_SENSORS_H
#define TEMPERATURE_SENSORS_H

#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// Функции для работы с датчиками температуры
void setupTemperatureSensors();
void scanDS18B20Sensors();
bool saveSensorIDsToFile();
bool loadSensorIDsFromFile();
bool compareSensorLists();
String addressToString(uint8_t* addr);
#endif
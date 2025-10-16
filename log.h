#ifndef LOGGING_H
#define LOGGING_H

#include <Arduino.h>
#include "BluetoothSerial.h"
#include "SPIFFS.h"

// Функции вывода
void printBoth(const String &message);
void printlnBoth(const String &message);
void printfBoth(const char *format, ...);

// Функции времени
String getLogTime();
String getUptimeString();

// Функции логирования
void logToFile(const String &message);
void sysLog(const String &message);
void logCommand(const String &source, const String &command);

#endif
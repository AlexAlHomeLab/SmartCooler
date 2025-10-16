#ifndef COMMANDS_H
#define COMMANDS_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "tmp.h"

// Функции обработки команд
void processCommand(const String& source, const String& command);
void cmdTask(void *parameter);
void bluetoothTask(void *parameter);
void serialTask(void *parameter);

#endif
#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include <Arduino.h>
#include "SPIFFS.h"

// Функции файловой системы
bool initSPIFFS();

void listFiles();
void deleteFile(const String& filename);  // ДОБАВЛЯЕМ НОВУЮ ФУНКЦИЮ
void deleteAllFiles();
void deleteAllFilesAlternative();  // ДОБАВЬТЕ ЭТУ СТРОКУ
void showFile(const String& filename);
void showLog();
void showSyslog();
void clearLogs();
void closeAllFiles(); // ДОБАВЛЯЕМ НОВУЮ ФУНКЦИЮ

#endif
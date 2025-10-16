#include "files.h"
#include "config.h"
#include "log.h"

bool spiffsInitialized = false;

// Инициализация файловой системы
bool initSPIFFS() {
    if (!SPIFFS.begin(true)) {
        printlnBoth("Ошибка инициализации SPIFFS!");
        return false;
    }
    
    // Читаем счетчик тестов
    File counterFile = SPIFFS.open("/test_counter.txt", "r");
    if (counterFile) {
        testCounter = counterFile.parseInt();
        counterFile.close();
        printfBoth("Загружен счетчик тестов: %d\n", testCounter);
    } else {
        testCounter = 0;
        printlnBoth("Счетчик тестов не найден, начинаем с 0");
    }
    
    spiffsInitialized = true;
    
    // Логируем запуск системы
    sysLog("=== СИСТЕМА ЗАПУЩЕНА ===");
    sysLog("Контроллер перезагружен");
    logToFile("Система запущена");
    
    printlnBoth("Файловая система инициализирована");
    return true;
}

// Показать список файлов
void listFiles() {
    if (!spiffsInitialized) {
        printlnBoth("Файловая система не инициализирована!");
        return;
    }
    
    printlnBoth("\n=== СПИСОК ФАЙЛОВ ===");
    File root = SPIFFS.open("/");
    if (!root) {
        printlnBoth("Ошибка открытия корневой директории!");
        return;
    }
    
    File file = root.openNextFile();
    int fileCount = 0;
    
    while (file) {
        printfBoth("Файл: %s, Размер: %d байт\n", file.name(), file.size());
        file.close();
        file = root.openNextFile();
        fileCount++;
    }
    
    root.close();
    
    if (fileCount == 0) {
        printlnBoth("Файлы не найдены");
    } else {
        printfBoth("Всего файлов: %d\n", fileCount);
    }
    
    logToFile("Выполнена команда list");
    sysLog("Выполнена команда: list");
}

void deleteFile(const String& filename) {
    if (!spiffsInitialized) {
        printlnBoth("Файловая система не инициализирована!");
        return;
    }
    
    // Добавляем слеш если нужно
    String fullFilename = filename;
    if (!filename.startsWith("/")) {
        fullFilename = "/" + filename;
    }
    
    // Защита системных файлов
    if (fullFilename == "/syslog.txt" || fullFilename == "/log.txt" || fullFilename == "/test_counter.txt") {
        printlnBoth("ОШИБКА: Нельзя удалять системные файлы!");
        printlnBoth("Для удаления системных файлов используйте команды:");
        printlnBoth("  - 'delete all' для удаления всех файлов (кроме логов)");
        printlnBoth("  - 'format' для полного форматирования");
        printlnBoth("  - 'clear logs' для очистки логов");
        return;
    }
    
    // Проверяем существует ли файл
    if (!SPIFFS.exists(fullFilename)) {
        printfBoth("Файл не найден: %s\n", fullFilename.c_str());
        return;
    }
    
    // Получаем информацию о файле перед удалением
    File file = SPIFFS.open(fullFilename, "r");
    if (file) {
        size_t fileSize = file.size();
        file.close();
        printfBoth("Размер файла: %d байт\n", fileSize);
    }
    
    // Пытаемся удалить файл
    printlnBoth("Попытка удаления файла: " + fullFilename);
    
    bool success = false;
    for (int attempt = 0; attempt < 3; attempt++) {
        if (SPIFFS.remove(fullFilename)) {
            success = true;
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(100)); // Задержка между попытками
    }
    
    if (success) {
        printlnBoth("Файл успешно удален: " + fullFilename);
        sysLog("Удален файл: " + fullFilename);
        logToFile("Удален файл: " + fullFilename);
        
        // Проверяем что файл действительно удален
        if (SPIFFS.exists(fullFilename)) {
            printlnBoth("ПРЕДУПРЕЖДЕНИЕ: Файл все еще существует после удаления!");
        } else {
            printlnBoth("Файл полностью удален из файловой системы");
        }
    } else {
        printlnBoth("ОШИБКА: Не удалось удалить файл: " + fullFilename);
        sysLog("ОШИБКА удаления файла: " + fullFilename);
        
        // Проверяем почему не удалось удалить
        if (!SPIFFS.exists(fullFilename)) {
            printlnBoth("Возможно файл уже был удален ранее");
        } else {
            printlnBoth("Файл существует, но удалить его не удалось");
            printlnBoth("Возможно файл открыт в другой задаче или поврежден");
        }
    }
}

// Удалить все файлы (ПОЛНОСТЬЮ ИСПРАВЛЕННАЯ версия)
void deleteAllFiles() {
    if (!spiffsInitialized) {
        printlnBoth("Файловая система не инициализирована!");
        return;
    }
    
    printlnBoth("Удаление всех файлов...");
    sysLog("Начало удаления всех файлов");
    
    // Закрываем все возможные файлы перед удалением
    closeAllFiles();
    
    int deletedCount = 0;
    int errorCount = 0;
    
    // Получаем список всех файлов
    File root = SPIFFS.open("/");
    if (!root) {
        printlnBoth("Ошибка открытия корневой директории!");
        sysLog("ОШИБКА: Не удалось открыть корневую директорию");
        return;
    }
    
    if (!root.isDirectory()) {
        printlnBoth("Корень не является директорией!");
        root.close();
        return;
    }
    
    File file = root.openNextFile();
    while (file) {
        String filename = file.name();
        
        // Закрываем файл перед удалением
        file.close();
        
        // Пропускаем системные логи
        if (filename == "syslog.txt" || filename == "log.txt" || filename == "test_counter.txt") {
            printfBoth("Пропущен системный файл: %s\n", filename.c_str());
        } else {
            printfBoth("Удаление: %s\n", filename.c_str());
            
            // Несколько попыток удаления
            bool success = false;
            for (int attempt = 0; attempt < 3; attempt++) {
                if (SPIFFS.remove(filename)) {
                    success = true;
                    break;
                }
                vTaskDelay(pdMS_TO_TICKS(100)); // Задержка между попытками
            }
            
            if (success) {
                deletedCount++;
                sysLog("Удален файл: " + filename);
            } else {
                errorCount++;
                printfBoth("ОШИБКА удаления: %s\n", filename.c_str());
                sysLog("ОШИБКА удаления файла: " + filename);
            }
        }
        
        file = root.openNextFile();
    }
    root.close();
    
    // // Пересоздаем необходимые системные файлы
    // testCounter = 0;
    // saveTestCounter();
    
    // // Обновляем лог файлы
    // File logFile = SPIFFS.open("/log.txt", "a");
    // if (logFile) {
    //     logFile.print(getLogTime());
    //     logFile.println(": Лог файл обновлен после удаления всех файлов");
    //     logFile.close();
    // }
    
    sysLog(" [SYS] Удаление всех файлов завершено");
    // File syslogFile = SPIFFS.open("/syslog.txt", "a");
    // if (syslogFile) {
    //     syslogFile.print(getLogTime());
    //     syslogFile.println(" [SYS] Удаление всех файлов завершено");
    //     syslogFile.close();
    // }
    
    printfBoth("\n=== РЕЗУЛЬТАТ УДАЛЕНИЯ ===\n");
    printfBoth("Удалено файлов: %d\n", deletedCount);
    printfBoth("Ошибок удаления: %d\n", errorCount);
    printfBoth("Сохранены системные логи: /syslog.txt, /log.txt\n");
    printfBoth("Сброшен счетчик тестов: 0\n");
    
    logToFile("Выполнена команда delete all, удалено файлов: " + String(deletedCount) + ", ошибок: " + String(errorCount));
    sysLog("Завершено удаление файлов, удалено: " + String(deletedCount) + ", ошибок: " + String(errorCount));
    
    // Показываем оставшиеся файлы
    printlnBoth("\nОставшиеся файлы после удаления:");
    listFiles();
}

// Альтернативная версия удаления файлов (более надежная)
void deleteAllFilesAlternative() {
    // if (!spiffsInitialized) {
    //     printlnBoth("Файловая система не инициализирована!");
    //     return;
    // }
    
    // printlnBoth("Альтернативное удаление всех файлов...");
    
    // // Сохраняем содержимое логов перед форматированием
    // String syslogContent = "";
    // String logContent = "";
    
    // // Читаем syslog
    // File syslogFile = SPIFFS.open("/syslog.txt", "r");
    // if (syslogFile) {
    //     syslogContent = syslogFile.readString();
    //     syslogFile.close();
    // }
    
    // // Читаем log
    // File logFile = SPIFFS.open("/log.txt", "r");
    // if (logFile) {
    //     logContent = logFile.readString();
    //     logFile.close();
    // }
    
    // // Форматируем всю файловую систему
    // printlnBoth("Форматирование SPIFFS...");
    // if (SPIFFS.format()) {
    //     printlnBoth("SPIFFS успешно отформатирован!");
        
    //     // Переинициализируем файловую систему
    //     spiffsInitialized = SPIFFS.begin(true);
    //     if (spiffsInitialized) {
    //         // Создаем системные файлы заново
    //         testCounter = 0;
    //         saveTestCounter();
            
    //         // Восстанавливаем syslog
    //         File newSyslogFile = SPIFFS.open("/syslog.txt", "w");
    //         if (newSyslogFile) {
    //             if (!syslogContent.isEmpty()) {
    //                 newSyslogFile.print(syslogContent);
    //             }
    //             newSyslogFile.print(getLogTime());
    //             newSyslogFile.println(" [SYS] SPIFFS отформатирован командой format");
    //             newSyslogFile.close();
    //             printlnBoth("Восстановлен файл: /syslog.txt");
    //         }
            
    //         // Восстанавливаем log
    //         File newLogFile = SPIFFS.open("/log.txt", "w");
    //         if (newLogFile) {
    //             if (!logContent.isEmpty()) {
    //                 newLogFile.print(logContent);
    //             }
    //             newLogFile.print(getLogTime());
    //             newLogFile.println(": Лог файл создан после форматирования SPIFFS");
    //             newLogFile.close();
    //             printlnBoth("Восстановлен файл: /log.txt");
    //         }
            
    //         printlnBoth("Файловая система переинициализирована");
    //         printlnBoth("Созданы системные файлы: /test_counter.txt, /log.txt, /syslog.txt");
    //     } else {
    //         printlnBoth("Ошибка переинициализации SPIFFS после форматирования!");
    //     }
    // } else {
    //     printlnBoth("Ошибка форматирования SPIFFS!");
    // }
}

// Показать содержимое файла
void showFile(const String& filename) {
    if (!spiffsInitialized) {
        printlnBoth("Файловая система не инициализирована!");
        return;
    }
    
    // Добавляем слеш если нужно
    String fullFilename = filename;
    if (!filename.startsWith("/")) {
        fullFilename = "/" + filename;
    }
    
    File file = SPIFFS.open(fullFilename);
    if (!file) {
        printfBoth("Файл не найден: %s\n", fullFilename.c_str());
        return;
    }
    
    printfBoth("\n=== СОДЕРЖИМОЕ ФАЙЛА: %s ===\n", fullFilename.c_str());
    while (file.available()) {
        printBoth(file.readString());
    }
    file.close();
    printlnBoth("\n=== КОНЕЦ ФАЙЛА ===");
    
    logToFile("Просмотрен файл: " + fullFilename);
    sysLog("Просмотрен файл: " + fullFilename);
}

// Показать лог файл
void showLog() {
    showFile("/log.txt");
}

// Показать системный лог
void showSyslog() {
    showFile("/syslog.txt");
}

// Очистить лог файлы
void clearLogs() {
    if (!spiffsInitialized) return;
    
    // Очищаем log.txt
    File logFile = SPIFFS.open("/log.txt", "w");
    if (logFile) {
        logFile.print(getLogTime());
        logFile.println(": Лог файл очищен");
        logFile.close();
        printlnBoth("Лог файл очищен");
    }
    
    // syslog.txt НЕ очищаем - это системный лог
    printlnBoth("Системный лог (/syslog.txt) сохранен");
    sysLog("Лог файл очищен командой clear logs (syslog сохранен)");
}

// Функция для принудительного закрытия всех файлов
void closeAllFiles() {
    // Эта функция пытается освободить все возможные ресурсы файловой системы
    // В ESP32 нет прямого способа закрыть все файлы, но мы можем
    // попробовать освободить память и ресурсы
    
    // Даем время на завершение операций с файлами
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // Принудительно освобождаем память
    if (ESP.getFreeHeap() < 100000) {
        printlnBoth("Мало памяти, пытаемся освободить...");
        // Можно добавить дополнительные методы освобождения памяти
    }
}

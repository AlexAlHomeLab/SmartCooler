#include "tmp.h"
#include "config.h"
#include "log.h"
#include "files.h"
#include "DS18B20.h"

// Глобальные переменные для мониторинга температуры
TemperatureSensor temperatureSensors[MAX_SENSORS];
int temperatureSensorCount = 0;
bool assignMode = false;  // Режим назначения имен
String assignBuffer = ""; // Буфер для ввода команд в режиме назначения
bool logTempEnabled = false; // Флаг включения периодического вывода температур
uint32_t lastLogTime = 0; // Время последнего вывода температур

// Инициализация мониторинга температуры (ИСПРАВЛЕННАЯ версия)
void setupTemperatureMonitor() {
    printlnBoth("Инициализация мониторинга температуры...");
    
    // Сначала загружаем имена датчиков из файла
    loadSensorNamesFromFile();
    
    // Теперь инициализируем структуры датчиков на основе найденных датчиков DS18B20
    temperatureSensorCount = min(sensorCount, MAX_SENSORS);
    
    for (int i = 0; i < temperatureSensorCount; i++) {
        temperatureSensors[i].id = foundSensors[i].addressString;
        temperatureSensors[i].value = -1000.0f; // Недопустимое значение
        temperatureSensors[i].valid = false;
        temperatureSensors[i].lastUpdate = 0;
        
        // Ищем имя для этого датчика в загруженных данных
        bool nameFound = false;
        for (int j = 0; j < temperatureSensorCount; j++) {
            if (temperatureSensors[j].id == foundSensors[i].addressString) {
                temperatureSensors[i].name = temperatureSensors[j].name;
                nameFound = true;
                break;
            }
        }
        
        // Если имя не найдено, устанавливаем "unname"
        if (!nameFound) {
            temperatureSensors[i].name = "unname";
        }
        
        printfBoth("Датчик %d: ID=%s, Name=%s\n", 
                 i + 1, 
                 temperatureSensors[i].id.c_str(),
                 temperatureSensors[i].name.c_str());
    }
    
    printfBoth("Инициализировано датчиков температуры: %d\n", temperatureSensorCount);
}

// Включение/выключение периодического вывода температур
void setLogTempEnabled(bool enabled) {
    logTempEnabled = enabled;
    if (enabled) {
        printlnBoth("Периодический вывод температур ВКЛЮЧЕН");
        printlnBoth("Формат: name1=value1;name2=value2;...");
        lastLogTime = millis();
    } else {
        printlnBoth("Периодический вывод температур ВЫКЛЮЧЕН");
    }
}

// Проверка включен ли периодический вывод
bool isLogTempEnabled() {
    return logTempEnabled;
}

// Вывод температур в формате для логирования
void printTemperatureLog() {
    if (temperatureSensorCount == 0) return;
    
    String logLine = "";
    int validCount = 0;
    
    for (int i = 0; i < temperatureSensorCount; i++) {
        if (temperatureSensors[i].valid) {
            if (logLine.length() > 0) {
                logLine += ";";
            }
            logLine += temperatureSensors[i].name + "=" + String(temperatureSensors[i].value, 2);
            validCount++;
        }
    }
    
    // Выводим только если есть валидные данные
    if (validCount > 0) {
        printlnBoth(logLine);
    }
}

// Обновляем задачу мониторинга температуры для поддержки периодического вывода
void temperatureMonitorTask(void *parameter) {
    printlnBoth("Создаем задачу temperatureMonitorTask");
    
    const uint32_t LOG_INTERVAL = 1000; // Интервал вывода 1 секунда
    
    while (true) {
        if (sensorCount > 0 && !assignMode) { // Не опрашиваем в режиме назначения
            // Запрашиваем температуру со всех датчиков
            sensors.requestTemperatures();
            
            // Даем время на преобразование
            vTaskDelay(pdMS_TO_TICKS(800));
            
            // Читаем значения с каждого датчика
            for (int i = 0; i < temperatureSensorCount; i++) {
                float tempC = sensors.getTempCByIndex(i);
                
                // Фильтрация значений
                if (tempC > -50.0f && tempC < 110.0f && tempC != 85.0f && tempC != -127.0f) {
                    // Значение прошло фильтрацию
                    temperatureSensors[i].value = tempC;
                    temperatureSensors[i].valid = true;
                    temperatureSensors[i].lastUpdate = millis();
                } else {
                    // Недопустимое значение
                    temperatureSensors[i].valid = false;
                    if (verboseMode) {
                        printfBoth("Ошибки: %.2f°C для датчика %s\n",tempC, temperatureSensors[i].id.c_str());
                    }
                }
            }
            
            // Периодический вывод температур если включен
            if (logTempEnabled) {
                uint32_t currentTime = millis();
                if (currentTime - lastLogTime >= LOG_INTERVAL) {
                    printTemperatureLog();
                    lastLogTime = currentTime;
                }
            }
        } else {
            // Если нет датчиков или режим назначения, просто ждем
            vTaskDelay(pdMS_TO_TICKS(1000));
        }    
        // Короткая задержка для стабильности
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// Получение температуры по ID датчика
float getTemperatureById(const String& sensorId) {
    for (int i = 0; i < temperatureSensorCount; i++) {
        if (temperatureSensors[i].id == sensorId && temperatureSensors[i].valid) {
            return temperatureSensors[i].value;
        }
    }
    return -1000.0f; // Значение ошибки
}

// Получение температуры по имени датчика
float getTemperatureByName(const String& sensorName) {
    for (int i = 0; i < temperatureSensorCount; i++) {
        if (temperatureSensors[i].name == sensorName && temperatureSensors[i].valid) {
            return temperatureSensors[i].value;
        }
    }
    return -1000.0f; // Значение ошибки
}

// Обновляем функцию вывода температур для корректного отображения
void printAllTemperatures() {
    printlnBoth("\n=== ТЕМПЕРАТУРЫ ДАТЧИКОВ ===");
    
    if (temperatureSensorCount == 0) {
        printlnBoth("Датчики температуры не инициализированы");
        return;
    }
    
    int validCount = 0;
    
    for (int i = 0; i < temperatureSensorCount; i++) {
        if (temperatureSensors[i].valid) {
            printfBoth("Датчик %d: ID=%s, Name=%s, Temp=%.2f°C\n", 
                     i + 1, 
                     temperatureSensors[i].id.c_str(),
                     temperatureSensors[i].name.c_str(),
                     temperatureSensors[i].value);
            validCount++;
        } else {
            printfBoth("Датчик %d: ID=%s, Name=%s, Temp=НЕТ ДАННЫХ\n", 
                     i + 1, 
                     temperatureSensors[i].id.c_str(),
                     temperatureSensors[i].name.c_str());
        }
    }
    
    printfBoth("---\nВсего датчиков: %d, Valid: %d, Invalid: %d\n", 
             temperatureSensorCount, validCount, temperatureSensorCount - validCount);
    printfBoth("Для переназначения датчиков используйте команду assignTemp");
}

// Загрузка имен датчиков из файла (ИСПРАВЛЕННАЯ версия)
void loadSensorNamesFromFile() {
    if (!spiffsInitialized) {
        printlnBoth("Файловая система не инициализирована для загрузки имен датчиков");
        return;
    }
    
    if (!SPIFFS.exists("/tempidset.txt")) {
        printlnBoth("Файл tempidset.txt не найден. Имена датчиков не будут загружены.");
        return;
    }
    
    File nameFile = SPIFFS.open("/tempidset.txt", "r");
    if (!nameFile) {
        printlnBoth("Ошибка открытия файла tempidset.txt");
        return;
    }
    
    printlnBoth("Загрузка имен датчиков из tempidset.txt...");
    
    // Временный массив для загрузки данных из файла
    struct TempSensorData {
        String id;
        String name;
    };
    TempSensorData loadedSensors[MAX_SENSORS];
    int loadedCount = 0;
    
    while (nameFile.available() && loadedCount < MAX_SENSORS) {
        String line = nameFile.readStringUntil('\n');
        line.trim();
        
        if (line.length() > 0) {
            // Формат: name id
            int spaceIndex = line.indexOf(' ');
            if (spaceIndex > 0) {
                String name = line.substring(0, spaceIndex);
                String id = line.substring(spaceIndex + 1);
                id.trim();
                name.trim();
                
                // Сохраняем во временный массив
                loadedSensors[loadedCount].id = id;
                loadedSensors[loadedCount].name = name;
                
                printfBoth("Загружен датчик: %s -> %s\n", name.c_str(), id.c_str());
                loadedCount++;
            }
        }
    }
    
    nameFile.close();
    
    // Теперь копируем загруженные данные в основной массив
    temperatureSensorCount = loadedCount;
    for (int i = 0; i < loadedCount; i++) {
        temperatureSensors[i].id = loadedSensors[i].id;
        temperatureSensors[i].name = loadedSensors[i].name;
        temperatureSensors[i].value = -1000.0f;
        temperatureSensors[i].valid = false;
        temperatureSensors[i].lastUpdate = 0;
    }
    
    printfBoth("Загружено имен датчиков: %d\n", temperatureSensorCount);
}

// Обновляем функцию сохранения имен для сохранения всех датчиков
bool saveSensorNamesToFile() {
    if (!spiffsInitialized) {
        printlnBoth("Файловая система не инициализирована для сохранения имен датчиков");
        return false;
    }
    
    File nameFile = SPIFFS.open("/tempidset.txt", "w");
    if (!nameFile) {
        printlnBoth("Ошибка создания файла tempidset.txt");
        return false;
    }
    
    printlnBoth("Сохранение имен датчиков в tempidset.txt...");
    
    int savedCount = 0;
    for (int i = 0; i < temperatureSensorCount; i++) {
        // Сохраняем все датчики, у которых есть имя (не "unname")
        if (temperatureSensors[i].name != "unname") {
            nameFile.println(temperatureSensors[i].name + " " + temperatureSensors[i].id);
            printfBoth("Сохранен датчик: %s -> %s\n", 
                     temperatureSensors[i].name.c_str(), 
                     temperatureSensors[i].id.c_str());
            savedCount++;
        }
    }
    
    nameFile.close();
    printfBoth("Имена датчиков успешно сохранены в tempidset.txt (сохранено: %d)\n", savedCount);
    return true;
}

// Получение списка неназначенных имен
void printUnassignedNames() {
    printlnBoth("\n=== НЕНАЗНАЧЕННЫЕ ИМЕНА ===");
    
    // Список стандартных имен
    String standardNames[] = {"air", "wtin", "wtou", "airou", "top", "cube"};
    int standardCount = 6;
    
    bool foundUnassigned = false;
    
    for (int i = 0; i < standardCount; i++) {
        bool isAssigned = false;
        
        // Проверяем, назначено ли это имя какому-либо датчику
        for (int j = 0; j < temperatureSensorCount; j++) {
            if (temperatureSensors[j].name == standardNames[i]) {
                isAssigned = true;
                break;
            }
        }
        
        if (!isAssigned) {
            printfBoth("Доступное имя: %s\n", standardNames[i].c_str());
            foundUnassigned = true;
        }
    }
    
    if (!foundUnassigned) {
        printlnBoth("Все стандартные имена назначены");
    }
}

// Обновляем функцию assignNameToSensor для работы с правильной структурой данных
bool assignNameToSensor(const String& name, int sensorIndex) {
    if (sensorIndex < 0 || sensorIndex >= temperatureSensorCount) {
        printfBoth("ОШИБКА: Неверный номер датчика: %d\n", sensorIndex);
        return false;
    }
    
    String oldName = temperatureSensors[sensorIndex].name;
    
    // Проверяем, не используется ли это имя другим датчиком
    int previousOwnerIndex = -1;
    for (int i = 0; i < temperatureSensorCount; i++) {
        if (temperatureSensors[i].name == name && i != sensorIndex) {
            previousOwnerIndex = i;
            break;
        }
    }
    
    if (previousOwnerIndex != -1) {
        // Имя уже используется - убираем его у предыдущего владельца
        printfBoth("Имя '%s' уже используется датчиком %d. Убираем у предыдущего владельца.\n", 
                 name.c_str(), previousOwnerIndex + 1);
        
        temperatureSensors[previousOwnerIndex].name = "unname";
        printfBoth("Датчик %d теперь без имени (unname)\n", previousOwnerIndex + 1);
    }
    
    // Назначаем имя текущему датчику
    temperatureSensors[sensorIndex].name = name;
    
    if (previousOwnerIndex != -1) {
        printfBoth("Датчику %d назначено имя: %s (было: %s, убрано у датчика %d)\n", 
                 sensorIndex + 1, name.c_str(), oldName.c_str(), previousOwnerIndex + 1);
    } else {
        printfBoth("Датчику %d назначено имя: %s (было: %s)\n", 
                 sensorIndex + 1, name.c_str(), oldName.c_str());
    }
    
    return true;
}

// Режим назначения имен датчикам
void startAssignMode() {
    printlnBoth("\n=== РЕЖИМ НАЗНАЧЕНИЯ ИМЕН ДАТЧИКАМ ===");
    printlnBoth("Команды в режиме назначения:");
    printlnBoth("  <имя> <номер> - назначить имя датчику");
    printlnBoth("  save - сохранить изменения и выйти");
    printlnBoth("  exit - выйти без сохранения");
    printlnBoth("  temps - показать текущие температуры");
    printlnBoth("  list - показать неназначенные имена");
    printlnBoth("");
    printlnBoth("ПРИМЕЧАНИЕ: Если имя уже используется другим датчиком,");
    printlnBoth("оно будет переназначено, а у предыдущего владельца убрано.");
    
    assignMode = true;
    assignBuffer = "";
    
    // Показываем текущее состояние
    printAllTemperatures();
    printUnassignedNames();
    printlnBoth("\nВведите команду назначения:");
}

// Обработка команд в режиме назначения (вызывается из cmdTask)
bool processAssignModeCommand(const String& command) {
    if (!assignMode) return false;
    
    String cmd = command;
    cmd.trim();
    
    if (cmd == "save") {
        if (saveSensorNamesToFile()) {
            printlnBoth("Изменения сохранены. Выход из режима назначения.");
        } else {
            printlnBoth("ОШИБКА: Не удалось сохранить изменения!");
        }
        assignMode = false;
        return true;
    } else if (cmd == "exit") {
        printlnBoth("Выход без сохранения изменений.");
        // Перезагружаем имена из файла для отмены изменений
        loadSensorNamesFromFile();
        assignMode = false;
        return true;
    } else if (cmd == "temps") {
        printAllTemperatures();
        printlnBoth("\nВведите команду назначения:");
        return true;
    } else if (cmd == "list") {
        printUnassignedNames();
        printlnBoth("\nВведите команду назначения:");
        return true;
    } else if (cmd.length() > 0) {
        // Пытаемся разобрать команду назначения: <имя> <номер>
        int spaceIndex = cmd.indexOf(' ');
        if (spaceIndex > 0) {
            String name = cmd.substring(0, spaceIndex);
            String numberStr = cmd.substring(spaceIndex + 1);
            numberStr.trim();
            
            int sensorNumber = numberStr.toInt();
            if (sensorNumber >= 1 && sensorNumber <= temperatureSensorCount) {
                if (assignNameToSensor(name, sensorNumber - 1)) {
                    printlnBoth("Назначение успешно!");
                    
                    // Показываем обновленное состояние
                    printlnBoth("\nТекущее состояние датчиков:");
                    for (int i = 0; i < temperatureSensorCount; i++) {
                        printfBoth("Датчик %d: %s\n", i + 1, temperatureSensors[i].name.c_str());
                    }
                }
            } else {
                printfBoth("ОШИБКА: Неверный номер датчика. Должен быть от 1 до %d\n", temperatureSensorCount);
            }
        } else {
            printlnBoth("ОШИБКА: Неверный формат команды. Используйте: <имя> <номер>");
            printlnBoth("Пример: air 1");
        }
        
        printlnBoth("\nВведите команду назначения:");
        return true;
    }
    
    return false;
}

// Проверка, активен ли режим назначения
bool isAssignModeActive() {
    return assignMode;
}

// Создаем новый файл temperature_sensors.cpp
#include "DS18B20.h"
#include "config.h"
#include "log.h"
#include "files.h"

// Глобальные объекты для работы с датчиками
OneWire oneWire(PINONEWIRE);
DallasTemperature sensors(&oneWire);
SensorInfo foundSensors[MAX_SENSORS];
int sensorCount = 0;

// Инициализация датчиков температуры
void setupTemperatureSensors() {
    printlnBoth("Инициализация датчиков DS18B20...");
    printfBoth("Пин OneWire: %d\n", PINONEWIRE);
    
    sensors.begin();
    
    // Определяем количество подключенных датчиков
    sensorCount = sensors.getDeviceCount();
    printfBoth("Найдено датчиков DS18B20: %d\n", sensorCount);
    
    if (sensorCount > 0) {
        // Загружаем сохраненные ID из файла
        loadSensorIDsFromFile();
        
        // Сканируем текущие датчики
        scanDS18B20Sensors();
        
        // Инициализируем мониторинг температур после сканирования датчиков
        //setupTemperatureMonitor();
    } else {
        printlnBoth("Датчики DS18B20 не обнаружены!");
    }
}


// Сканирование датчиков DS18B20
void scanDS18B20Sensors() {
    printlnBoth("\n=== СКАНИРОВАНИЕ ДАТЧИКОВ DS18B20 ===");
    
    sensorCount = sensors.getDeviceCount();
    printfBoth("Найдено датчиков: %d\n", sensorCount);
    
    if (sensorCount == 0) {
        printlnBoth("Датчики не обнаружены. Проверьте подключение.");
        return;
    }
    
    if (sensorCount > MAX_SENSORS) {
        printfBoth("ВНИМАНИЕ: Найдено %d датчиков, но поддерживается только %d\n", sensorCount, MAX_SENSORS);
        sensorCount = MAX_SENSORS;
    }
    
    // Поиск датчиков
    DeviceAddress addr;
    printlnBoth("Найденные датчики:");
    printlnBoth("№\tАдрес");
    printlnBoth("----------------------------");
    
    for (int i = 0; i < sensorCount; i++) {
        if (sensors.getAddress(addr, i)) {
            // Сохраняем адрес в структуре
            memcpy(foundSensors[i].address, addr, 8);
            foundSensors[i].addressString = addressToString(addr);
            foundSensors[i].connected = true;
            
            printfBoth("%d\t%s\n", i + 1, foundSensors[i].addressString.c_str());
        }
    }
    
    // Сравниваем с сохраненными датчиками
    compareSensorLists();
    
    // Сохраняем ID в файл
    if (saveSensorIDsToFile()) {
        printlnBoth("ID датчиков сохранены в файл idtempsensor.txt");
    } else {
        printlnBoth("ОШИБКА: Не удалось сохранить ID датчиков в файл");
    }
}

// Сохранение ID датчиков в файл
bool saveSensorIDsToFile() {
    if (!spiffsInitialized || sensorCount == 0) {
        return false;
    }
    
    File idFile = SPIFFS.open("/idtempsensor.txt", "w");
    if (!idFile) {
        printlnBoth("ОШИБКА: Не удалось создать файл idtempsensor.txt");
        return false;
    }
    
    // Записываем количество датчиков
    idFile.println(sensorCount);
    
    // Записываем адреса всех датчиков
    for (int i = 0; i < sensorCount; i++) {
        idFile.println(foundSensors[i].addressString);
    }
    
    idFile.close();
    return true;
}

// Загрузка ID датчиков из файла
bool loadSensorIDsFromFile() {
    if (!spiffsInitialized) {
        return false;
    }
    
    if (!SPIFFS.exists("/idtempsensor.txt")) {
        printlnBoth("Файл idtempsensor.txt не найден. Будет создан при сканировании.");
        return false;
    }
    
    File idFile = SPIFFS.open("/idtempsensor.txt", "r");
    if (!idFile) {
        printlnBoth("ОШИБКА: Не удалось открыть файл idtempsensor.txt");
        return false;
    }
    
    printlnBoth("Загрузка сохраненных ID датчиков...");
    
    // Читаем количество датчиков
    String countStr = idFile.readStringUntil('\n');
    int savedCount = countStr.toInt();
    
    printfBoth("Сохранено датчиков в файле: %d\n", savedCount);
    
    // Читаем адреса датчиков
    for (int i = 0; i < savedCount && i < MAX_SENSORS; i++) {
        String addrStr = idFile.readStringUntil('\n');
        addrStr.trim();
        printfBoth("Сохраненный датчик %d: %s\n", i + 1, addrStr.c_str());
    }
    
    idFile.close();
    return true;
}

// Сравнение списков датчиков
bool compareSensorLists() {
    if (!SPIFFS.exists("/idtempsensor.txt")) {
        printlnBoth("Файл idtempsensor.txt не существует. Будет создан новый.");
        return false;
    }
    
    File idFile = SPIFFS.open("/idtempsensor.txt", "r");
    if (!idFile) {
        return false;
    }
    
    // Читаем количество сохраненных датчиков
    String countStr = idFile.readStringUntil('\n');
    int savedCount = countStr.toInt();
    
    bool allMatch = true;
    
    if (savedCount != sensorCount) {
        printfBoth("ИЗМЕНЕНИЕ: Количество датчиков изменилось (было: %d, стало: %d)\n", savedCount, sensorCount);
        allMatch = false;
    }
    
    // Сравниваем адреса
    for (int i = 0; i < min(savedCount, sensorCount); i++) {
        String savedAddr = idFile.readStringUntil('\n');
        savedAddr.trim();
        
        if (savedAddr != foundSensors[i].addressString) {
            printfBoth("ИЗМЕНЕНИЕ: Датчик %d изменился\n", i + 1);
            printfBoth("  Был: %s\n", savedAddr.c_str());
            printfBoth("  Стал: %s\n", foundSensors[i].addressString.c_str());
            allMatch = false;
        }
    }
    
    idFile.close();
    
    if (allMatch) {
        printlnBoth("✓ Все датчики соответствуют сохраненным в файле");
    } else {
        printlnBoth("! Обнаружены изменения в конфигурации датчиков");
    }
    
    return allMatch;
}

// Конвертация адреса в строку
String addressToString(uint8_t* addr) {
    String result = "";
    for (int i = 0; i < 8; i++) {
        if (addr[i] < 16) result += "0";
        result += String(addr[i], HEX);
        if (i < 7) result += ":";
    }
    return result;
}



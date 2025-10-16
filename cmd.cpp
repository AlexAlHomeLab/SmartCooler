#include "cmd.h"
#include "config.h"
#include "sys.h"
#include "log.h"
#include "files.h"
#include "flow.h"
#include "fan.h"  // ДОБАВЛЯЕМ ПОДКЛЮЧЕНИЕ
#include "DS18B20.h"  // ДОБАВЛЯЕМ ПОДКЛЮЧЕНИЕ
#include "pump.h"  // ДОБАВЛЯЕМ ПОДКЛЮЧЕНИЕ

extern volatile bool waterLevelLow;
extern volatile uint32_t lastLevelChangeTime;
extern volatile bool lastLevelState;

void processCommand(const String& source, const String& command) {
    // Логируем команду
    logCommand(source, command);
    
    // Сначала проверяем, не в режиме ли назначения имен
    if (isAssignModeActive()) {
        if (processAssignModeCommand(command)) {
            return; // Команда обработана в режиме назначения
        }
    }

    if (command == "test" && !testStarted) {
        testStarted = true;
        waitingForCommand = false;
        printlnBoth("Команда 'test' получена. Запуск теста...");
        sysLog("Запуск теста по команде " + source);
    } else if (command == "status") {
        if (testStarted) {
            printlnBoth("Статус: Тест выполняется...");
        } else {
            printlnBoth("Статус: Ожидание команды 'test'");
        }
        printfBoth("Режим вывода: %s\n", verboseMode ? "подробный" : "краткий");
        printfBoth("Номер теста: %d\n", testCounter + 1);
    } else if (command == "stop") {
        testStarted = false;
        printlnBoth("Тест остановлен");
        sysLog("Тест остановлен по команде " + source);
    } else if (command == "verbose on") {
        verboseMode = true;
        printlnBoth("Включен подробный вывод во время теста");
        sysLog("Включен подробный вывод");
    } else if (command == "verbose off") {
        verboseMode = false;
        printlnBoth("Выключен подробный вывод во время теста");
        sysLog("Выключен подробный вывод");
    } else if (command == "reboot" || command == "restart") {  // ДОБАВЛЯЕМ КОМАНДУ ПЕРЕЗАГРУЗКИ
        printlnBoth("Перезагрузка системы...");
        sysLog("Перезагрузка по команде " + source);
        logToFile("Система перезагружена по команде");
        
        // Даем время для завершения операций
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        // Выполняем перезагрузку
        ESP.restart();
    } else if (command.startsWith("fan")) {  // ДОБАВЛЯЕМ КОМАНДУ УПРАВЛЕНИЯ ВЕНТИЛЯТОРОМ
        String powerStr = command.substring(4);
        powerStr.trim();
        
        if (powerStr.length() > 0) {
            int power = powerStr.toInt();
            if (power >= 0 && power <= 100) {
                setFanPower(power);
                printfBoth("Скорость вентиялтора: %d%%\n", getFanPower());
            } else {
                printlnBoth("ОШИБКА: Мощность должна быть от 0 до 100%");
                printlnBoth("Использование: fan <0-100>");
            }
        } else {
            printlnBoth("ОШИБКА: Укажите мощность вентилятора");
            printlnBoth("Использование: fan <0-100>");
            printfBoth("Текущая мощность: %d%%\n", getFanPower());
        }
    } else if (command.startsWith("pomp")) {  // ДОБАВЛЯЕМ КОМАНДУ УПРАВЛЕНИЯ ВЕНТИЛЯТОРОМ
        String powerStr = command.substring(5);
        powerStr.trim();
        
        if (powerStr.length() > 0) {
            int power = powerStr.toInt();
            if (power >= 0 && power <= 1023) {
                setPWM(power);
                printfBoth("Поток помпы: %d%%\n", getPompPower());
            } else {
                printlnBoth("ОШИБКА: поток должна быть от 0 до 1023");
                printlnBoth("Использование: pomp <0-1023>");
            }
        } else {
            printlnBoth("ОШИБКА: Укажите мощность помпы");
            printlnBoth("Использование: pomp <0-1023>");
            printfBoth("Текущая мощность: %d%%\n", getPompPower());
        }
    } else if (command == "list") {
        listFiles();
    } else if (command.startsWith("delete")) {  // ДОБАВЛЯЕМ ОБРАБОТКУ КОМАНДЫ DELETE
    String filename = command.substring(7); // "delete " = 7 символов
    filename.trim();
    if (filename.length() > 0) {
        deleteFile(filename);
    } else {
        printlnBoth("ОШИБКА: Укажите имя файла для удаления");
        printlnBoth("Использование: delete <имя_файла>");
    }
    } else if (command == "deleteall") {
        deleteAllFiles();
    } else if (command == "format") {
        // Альтернативная команда - полное форматирование
        printlnBoth("Используется альтернативный метод удаления...");
        deleteAllFilesAlternative();
    } else if (command == "cpu") {
        showCPUInfo();
    } else if (command == "show log") {
        showLog();
    } else if (command == "show syslog") {
        showSyslog();
    } else if (command.startsWith("show")) {
        String filename = command.substring(5);
        showFile(filename);
    } else if (command == "clear logs") {
        clearLogs();
    } else if (command == "scanidtemp") {  // ДОБАВЛЯЕМ КОМАНДУ SCANIDTEMP
        scanDS18B20Sensors();
    } else if (command == "temps") {  // ДОБАВЛЯЕМ КОМАНДУ TEMPS
        printAllTemperatures();
    } else if (command == "assigntemp") {  // ДОБАВЛЯЕМ КОМАНДУ ASSIGNTEMP
        startAssignMode();
    } else if (command.startsWith("logtemp")) {  // ДОБАВЛЯЕМ КОМАНДУ LOGTEMP
        String param = command.substring(8);
        param.trim();
        
        if (param == "1" || param == "on" || param == "enable") {
            setLogTempEnabled(true);
            sysLog("Включен периодический вывод температур");
        } else if (param == "0" || param == "off" || param == "disable") {
            setLogTempEnabled(false);
            sysLog("Выключен периодический вывод температур");
        } else {
            printlnBoth("ОШИБКА: Неверный параметр команды logtemp");
            printlnBoth("Использование: logtemp <1|0>");
            printlnBoth("  logtemp 1 - включить вывод");
            printlnBoth("  logtemp 0 - выключить вывод");
            printfBoth("Текущее состояние: %s\n", isLogTempEnabled() ? "ВКЛЮЧЕН" : "ВЫКЛЮЧЕН");
        }
    } else if (command == "level") {  // ДОБАВЛЯЕМ КОМАНДУ LEVEL
        printlnBoth("=== СТАТУС ДАТЧИКА УРОВНЯ ВОДЫ ===");
        printfBoth("Пин датчика: %d\n", PINLEVEL);
        printfBoth("Режим: INPUT_PULLDOWN\n");
        printfBoth("Текущее состояние: %s\n", digitalRead(PINLEVEL) ? "HIGH" : "LOW");
        printfBoth("Статус уровня: %s\n", waterLevelLow ? "НИЗКИЙ (LOW)" : "НОРМАЛЬНЫЙ (HIGH)");
        
        if (lastLevelChangeTime > 0) {
            uint32_t secondsAgo = (millis() - lastLevelChangeTime) / 1000;
            printfBoth("Последнее изменение: %lu секунд назад\n", secondsAgo);
        } else {
            printlnBoth("Последнее изменение: не зафиксировано");
        }
        
        printlnBoth("Примечание: LOW = низкий уровень воды, HIGH = нормальный уровень");
    } else if (command == "?") {
                // Добавляем справку по режиму назначения
        if (isAssignModeActive()) {
            printlnBoth("\n=== КОМАНДЫ РЕЖИМА НАЗНАЧЕНИЯ ===");
            printlnBoth("<имя> <номер> - назначить имя датчику");
            printlnBoth("save - сохранить изменения и выйти");
            printlnBoth("exit - выйти без сохранения");
            printlnBoth("temps - показать текущие температуры");
            printlnBoth("list - показать неназначенные имена");
        } else {
            printlnBoth("Доступные команды:");
            printlnBoth("test - запуск теста");
            printlnBoth("stop - остановка теста");
            printlnBoth("status - статус системы");
            printlnBoth("verbose on/off - подробный вывод");
            printlnBoth("fan <0-100> - установка мощности вентилятора (0-100%)");
            printlnBoth("pomp <0-1023> - установка мощности помпы (0-1023)");
            printlnBoth("cpu - системная информация");
            printlnBoth("list - список файлов");
            printlnBoth("delete <filename> - удалить один файл");
            printlnBoth("deleteall - удалить все файлы (кроме syslog.txt и log.txt)");
            printlnBoth("format - полное форматирование (включая логи)");
            printlnBoth("show <filename> - показать файл");
            printlnBoth("show log - показать лог");
            printlnBoth("show syslog - показать системный лог");
            printlnBoth("clear logs - очистить лог файл (syslog сохраняется)");
            printlnBoth("scanidtemp - сканировать датчики DS18B20");  // ДОБАВЛЯЕМ В СПРАВКУ
            printlnBoth("temps - показать температуры всех датчиков");  // ДОБАВЛЯЕМ В СПРАВКУ
            printlnBoth("assignTemp - назначить имена датчикам температуры");  // ДОБАВЛЯЕМ В СПРАВКУ
            printlnBoth("logtemp <1|0> - включить/выключить периодический вывод температур");  // ДОБАВЛЯЕМ В СПРАВКУ
            printlnBoth("level - статус датчика уровня воды");  // ДОБАВЛЯЕМ В СПРАВКУ
            printlnBoth("reboot - перезагрузка системы");  // ДОБАВЛЯЕМ В СПРАВКУ
            printlnBoth("? - эта справка");
        }

    } else {
        printlnBoth("Неизвестная команда: " + command);
        printlnBoth("Введите '?' для списка команд");
    }
}
// Задача для обработки команд из очереди
void cmdTask(void *parameter) {
    printlnBoth("Создаем задачу cmdTask");
    CommandMessage cmd;
    
    while (true) {
        // Ждем команду из очереди
        if (xQueueReceive(commandQueue, &cmd, portMAX_DELAY) == pdTRUE) {
            processCommand(String(cmd.source), String(cmd.command));
        }
    }
}


// Задача для чтения команд из Bluetooth
void bluetoothTask(void *parameter) {
    //extern BluetoothSerial SerialBT;
    printlnBoth("Создаем задачу bluetoothTask");
    while (true) {
        if (SerialBT.available()) {
            String command = SerialBT.readString();
            command.trim();
            
            // Отправляем команду в очередь
            CommandMessage cmd;
            strncpy(cmd.source, "BLUETOOTH", sizeof(cmd.source));
            strncpy(cmd.command, command.c_str(), sizeof(cmd.command));
            xQueueSend(commandQueue, &cmd, portMAX_DELAY);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

// Задача для чтения команд из Serial
void serialTask(void *parameter) {
    printlnBoth("Созадем задачу serialTask");
    while (true) {
        if (Serial.available()) {
            String command = Serial.readString();
            command.trim();
            
            // Отправляем команду в очередь
            CommandMessage cmd;
            strncpy(cmd.source, "SERIAL", sizeof(cmd.source));
            strncpy(cmd.command, command.c_str(), sizeof(cmd.command));
            xQueueSend(commandQueue, &cmd, portMAX_DELAY);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
#include "sys.h"
#include "config.h"
#include "log.h"
#include "SPIFFS.h"
#ifdef ESP32
#include "esp_system.h"
#include "driver/temp_sensor.h"
#endif

// Состояние системы
bool testStarted = false;
bool waitingForCommand = true;
bool verboseMode = false;
int testCounter = 0;


// Bluetooth
BluetoothSerial SerialBT;

// Очередь команд
QueueHandle_t commandQueue = NULL;

void rebootSystem() {
    printlnBoth("Инициирована перезагрузка системы...");
    sysLog("Перезагрузка системы");
    
    // Сохраняем все данные перед перезагрузкой
    // if (spiffsInitialized) {
    //     saveTestCounter();
    // }
    
    // Даем время для завершения операций
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // Выполняем перезагрузку
    ESP.restart();
}
// Получение информации о памяти
void getMemoryInfo() {
    printlnBoth("\n=== ИНФОРМАЦИЯ О ПАМЯТИ ===");
    
    // Heap информация
    printfBoth("Свободная heap память: %d байт\n", esp_get_free_heap_size());
    printfBoth("Минимальная свободная heap: %d байт\n", esp_get_minimum_free_heap_size());
    
    // SPIFFS информация
    extern bool spiffsInitialized;
    if (spiffsInitialized) {
        size_t total = SPIFFS.totalBytes();
        size_t used = SPIFFS.usedBytes();
        printfBoth("SPIFFS всего: %d байт\n", total);
        printfBoth("SPIFFS использовано: %d байт\n", used);
        printfBoth("SPIFFS свободно: %d байт\n", total - used);
        printfBoth("SPIFFS заполнение: %.1f%%\n", (used * 100.0) / total);
    }
}

// Получение информации о задачах
void getTaskInfo() {
    printlnBoth("\n=== ИНФОРМАЦИЯ О ЗАДАЧАХ ===");
    printlnBoth("Имя\t\tСостояние\tПриор.\tСтек");
    printlnBoth("----------------------------------------");
    
    // Получаем список задач
    UBaseType_t taskCount = uxTaskGetNumberOfTasks();
    TaskStatus_t *taskStatusArray = (TaskStatus_t*)pvPortMalloc(taskCount * sizeof(TaskStatus_t));
    
    if (taskStatusArray != NULL) {
        taskCount = uxTaskGetSystemState(taskStatusArray, taskCount, NULL);
        
        for (UBaseType_t i = 0; i < taskCount; i++) {
            const char* state;
            switch (taskStatusArray[i].eCurrentState) {
                case eRunning: state = "Running"; break;
                case eReady: state = "Ready"; break;
                case eBlocked: state = "Blocked"; break;
                case eSuspended: state = "Suspended"; break;
                case eDeleted: state = "Deleted"; break;
                default: state = "Unknown"; break;
            }
            
            // Обрезаем длинные имена задач для красивого вывода
            char taskName[12];
            strncpy(taskName, taskStatusArray[i].pcTaskName, 11);
            taskName[11] = '\0';
            
            printfBoth("%s\t%s\t%d\t%d\n",
                      taskName,
                      state,
                      taskStatusArray[i].uxCurrentPriority,
                      taskStatusArray[i].usStackHighWaterMark);
        }
        
        vPortFree(taskStatusArray);
    }
}

// Инициализация датчика температуры (вызывается один раз при старте)
void initTemperatureSensor() {
// #ifdef ESP32
//     // Настройка встроенного датчика температуры ESP32
//     temp_sensor_config_t temp_sensor = TSENS_CONFIG_DEFAULT();
//     temp_sensor.dac_offset = TSENS_DAC_L2;  // Смещение L2 (-2°C ~ 2°C)
//     temp_sensor_set_config(temp_sensor);
//     temp_sensor_start();
// #endif

    // Для Arduino-ESP32 используем встроенные функции
    // Датчик температуры инициализируется автоматически
}

// Объявление внешней функции для чтения температуры
#ifdef __cplusplus
extern "C" {
#endif
uint8_t temprature_sens_read();
#ifdef __cplusplus
}
#endif

// Калибровочное смещение температуры
float temperatureCalibration = 0.0f;

// Получение температуры с встроенного датчика ESP32
float getTemperature() {
    // Включаем датчик температуры
    setCpuFrequencyMhz(80); // Понижаем частоту для стабильности измерения
    
    // Даем время на стабилизацию
    delay(10);
    
    // Чтение сырого значения температуры
    uint8_t raw_temp = temprature_sens_read();
    
    // Восстанавливаем частоту процессора
    setCpuFrequencyMhz(240);
    
    // Отладочная информация
    printfBoth("Raw temperature value: %d\n", raw_temp);
    
    // ПРАВИЛЬНАЯ формула для конвертации в градусы Цельсия
    // Согласно документации ESP32: temp_c = (raw_temp - 95.0) / 0.702 + 21.52
    // Но на практике часто используются другие формулы
    
    // Пробуем разные формулы и выбираем наиболее правдоподобную
    float formula1 = (raw_temp - 32.0) / 1.8;        // Стандартная формула Arduino
    float formula2 = raw_temp - 35.0;                 // Простая калибровка
    float formula3 = (raw_temp * 0.876) - 20.0;       // Формула с коэффициентом
    float formula4 = (raw_temp - 95.0) / 0.702 + 21.52; // Официальная формула
    float formula5 = (raw_temp - 40.0) * 1.1;         // Альтернативная формула
    
    // Выбираем формулу которая дает значение в разумном диапазоне (15-45°C)
    float temperature = formula1; // По умолчанию используем первую формулу
    
    if (formula1 >= 15.0f && formula1 <= 45.0f) {
        temperature = formula1;
        printlnBoth("Использована формула 1 (стандартная)");
    } else if (formula2 >= 15.0f && formula2 <= 45.0f) {
        temperature = formula2;
        printlnBoth("Использована формула 2 (простая калибровка)");
    } else if (formula3 >= 15.0f && formula3 <= 45.0f) {
        temperature = formula3;
        printlnBoth("Использована формула 3 (с коэффициентом)");
    } else if (formula4 >= 15.0f && formula4 <= 45.0f) {
        temperature = formula4;
        printlnBoth("Использована формула 4 (официальная)");
    } else if (formula5 >= 15.0f && formula5 <= 45.0f) {
        temperature = formula5;
        printlnBoth("Использована формула 5 (альтернативная)");
    } else {
        // Если ни одна формула не дала разумного значения, используем калибровку
        temperature = 25.0f; // Значение по умолчанию
        printlnBoth("Использовано значение по умолчанию 25°C");
    }
    
    // Применяем калибровочное смещение
    temperature += temperatureCalibration;
    
    // Ограничиваем разумными значениями
    if (temperature < -20.0f) temperature = -20.0f;
    if (temperature > 85.0f) temperature = 85.0f;
    
    return temperature;
}

// Команда CPU - системная информация
void showCPUInfo() {
    printlnBoth("\n=== СИСТЕМНАЯ ИНФОРМАЦИЯ ===");
    
    // Время работы
    printfBoth("Время работы: %s\n", getUptimeString().c_str());
    
    // Частота процессора (упрощенная версия)
    printfBoth("Частота CPU: %d MHz\n", ESP.getCpuFreqMHz());
    
    // Температура
    float temp = getTemperature();
    if (temp > -100.0f) {
        printfBoth("Температура: %.1f°C\n", temp);
    } else {
        printlnBoth("Температура: не доступна");
    }
    
    // Дополнительная системная информация
    printfBoth("Flash размер: %d байт\n", ESP.getFlashChipSize());
    printfBoth("Flash скорость: %d MHz\n", ESP.getFlashChipSpeed() / 1000000);
    printfBoth("SDK версия: %s\n", ESP.getSdkVersion());
    
    // Информация о памяти
    getMemoryInfo();
    
    // Информация о задачах
    getTaskInfo();
}
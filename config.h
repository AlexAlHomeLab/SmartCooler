#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <OneWire.h>             
#include <DallasTemperature.h>  
#include <BluetoothSerial.h>


// Конфигурация пинов
#define PUMP_PIN 16     //Пин шим помпы
#define PINFLOW 17      //Пин импульсов датчика потока
#define PINZERO 19      //Пин детектора нуля диммера
#define PINDIM 32       //Пин управления диммером
#define PINONEWIRE 25   //Пин для датчиков температуры DS18B20  // ДОБАВЛЯЕМ
#define PINLEVEL 18     //Пин датчика уровня воды
#define PINBUTTON 5     //Пин кнопки

// Конфигурация тестирования
#define ARRAY_SIZE 1024
#define TEST_DURATION_MS 1000   // 1 секунда на каждое значение ШИМ
#define NO_FLOW_TIMEOUT_MS 500  // 500 мс ожидания импульсов
#define STABILIZATION_MS 200    // 200 мс стабилизации

// Калибровка счетчика воды
#define ML_PER_PULSE 1.7289f    // Миллилитров на 1 импульс
#define MIN_PULSE_INTERVAL 20000 // Минимальный интервал 20000 микросекунд (20ms)

// Настройки диммера вентилятора (дублируем здесь для надежности)
#define FAN_MAX_ANGLE 95        // Максимальный угол отсечки (95°)
#define FAN_MIN_ANGLE 20        // Минимальный угол отсечки (20°)
#define AC_FREQUENCY 50         // Частота сети 50 Гц
#define PERIOD_US 10000         // Период полуволны 10000 мкс (10 мс)

//Настройка датчиков температуры 
#define MAX_SENSORS 10

// Настройки безопасности
#define REBOOT_DELAY_MS 2000  // Задержка перед перезагрузкой для завершения операций

// Задачи FreeRTOS
extern TaskHandle_t remoteXYTaskHandle;
extern TaskHandle_t serialTaskHandle;
extern TaskHandle_t buttonTaskHandle;
extern TaskHandle_t mainLogicTaskHandle;

//переменные (ТОЛЬКО ОБЪЯВЛЕНИЯ)
// Состояние системы
extern bool testStarted;
extern bool waitingForCommand;
extern bool verboseMode;
extern int testCounter;
extern bool lastConnectionStateXY;

extern int buttonstate;
//Переменные блютуз
extern BluetoothSerial SerialBT;

//Переменные файловой системы
extern bool spiffsInitialized;

//Переменные командного процессора
extern QueueHandle_t commandQueue;

// Глобальные переменные для тестирования датчика и помпы
extern float flowData[ARRAY_SIZE];
extern volatile int pompPower;
// Глобальные переменные датчика потока
extern volatile uint32_t pulseCount;
extern volatile uint64_t lastPulseTime;
extern volatile uint64_t pulseIntervals;
extern volatile uint32_t validPulses;
extern volatile uint32_t measurementPulseCount;
extern portMUX_TYPE timerMux;
extern int testCounter;

// Переменные для управления вентилятором 
extern volatile int fanPower;
extern volatile bool zeroCrossDetected;

// Переменные для датчика уровня воды
extern volatile bool waterLevelLow;
extern volatile uint32_t lastLevelChangeTime;
extern volatile bool lastLevelState;

// Переменные для датчика температуры
extern OneWire oneWire;
extern DallasTemperature sensors;
extern int sensorCount;

// Структура для датчиков температуры
struct SensorInfo {
    uint8_t address[8];
    String addressString;
    bool connected;
};
extern SensorInfo foundSensors[MAX_SENSORS];

// Структура для хранения данных датчика температуры
struct TemperatureSensor {
    String id;
    String name;
    float value;
    bool valid;
    uint32_t lastUpdate;
};
extern TemperatureSensor temperatureSensors[];
extern int temperatureSensorCount;
extern bool assignMode;
extern String assignBuffer; // Буфер для ввода команд в режиме назначения
extern bool logTempEnabled;

//// Структура для команд
typedef struct {
    char source[16];  // "SERIAL" или "BLUETOOTH"
    char command[32]; // Текст команды
} CommandMessage;

#endif
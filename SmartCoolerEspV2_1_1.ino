// Подключаем все модули
#include "xy.h"
#include "config.h"
#include "sys.h"
#include "log.h"
#include "files.h"
#include "cmd.h"
#include "DS18B20.h"
#include "level.h"
#include "flow.h"
#include "pump.h"
#include "fan.h"
#include "tmp.h"
#include "menu.h"

void setup() {
  Serial.begin(115200);
  RemoteXY_Init();
  // Создаем очередь для команд
  commandQueue = xQueueCreate(10, sizeof(CommandMessage));
  if (commandQueue == NULL) {
    Serial.println("Ошибка создания очереди команд!");
    while (1) vTaskDelay(portMAX_DELAY);
  }

  // Инициализация файловой системы
  initSPIFFS();
  // Инициализация встроенного датчика температуры
  initTemperatureSensor();
  // Инициализация датчиков DS18B20  // ДОБАВЛЯЕМ
  setupTemperatureSensors();
  //Инициализация мониторинга датчиков температуры
  setupTemperatureMonitor();

  // Инициализация Bluetooth
  // ИНИЦИАЛИЗАЦИЯ BLUETOOTH ОТКЛЮЧЕНА - используем RemoteXY BLE
  // SerialBT.begin("SmartCoolerV2.1");
  printlnBoth("Bluetooth отключен - используется RemoteXY BLE");
  printlnBoth("Подключитесь через приложение RemoteXY к 'HLCooler'");

  //printlnBoth("Bluetooth инициализирован");
  //printlnBoth("Имя устройства: SmartCoolerV2.1");

  //Инициализация управления вентилятором
  setupFanControl();
  //Иницализация управления помпой и счетчиком воды
  setupPumpControl();
  // Ожидание стабилизации Serial
  vTaskDelay(pdMS_TO_TICKS(2000));

  // Задачи FreeRTOS
  TaskHandle_t remoteXYTaskHandle = NULL;
  TaskHandle_t serialTaskHandle = NULL;
  TaskHandle_t buttonTaskHandle = NULL;
  TaskHandle_t mainLogicTaskHandle = NULL;

  // Создание задач
  xTaskCreate(pumpControlTask,"Pump Control", 4096,NULL,1,NULL);
  xTaskCreate(bluetoothTask,"Bluetooth Reader",2048,NULL, 2, NULL); // Более высокий приоритет для быстрого чтения
  xTaskCreate(serialTask, "Serial Reader", 2048, NULL, 2,NULL);     // Более высокий приоритет для быстрого чтения
  xTaskCreate(cmdTask,"Command Processor",4096,NULL, 1, NULL);      // Стандартный приоритет для обработки
  xTaskCreate(fanControlTask,"Fan Control",2048,NULL,3, NULL);
  xTaskCreate(waterLevelTask, "Water Level",2048,NULL,2, NULL);       // Средний приоритет
  xTaskCreate(temperatureMonitorTask,"Temperature Monitor",4096,NULL, 2, NULL);
  //Создание задач с выбором ядка процессора
  xTaskCreatePinnedToCore(remoteXYTask,"RemoteXY Task",8192,NULL,3,&remoteXYTaskHandle, 0);
  xTaskCreatePinnedToCore(buttonTask,"Button Task",2048,NULL,4,&buttonTaskHandle, 0);
  printlnBoth("Инициализация завершена");

  printlnBoth("'?' для получения списка команд");
}

void loop() {
  // Основной цикл не используется, все задачи работают независимо
  vTaskDelay(pdMS_TO_TICKS(1000));
}

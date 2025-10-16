#define REMOTEXY_MODE__ESP32CORE_BLE
#include <BLEDevice.h>
#include <BluetoothSerial.h>

// настройки соединения 
#define REMOTEXY_BLUETOOTH_NAME "HLCooler"
#define REMOTEXY_ACCESS_PASSWORD "12345"

#include <RemoteXY.h>

// конфигурация интерфейса RemoteXY  
#pragma pack(push, 1)  
uint8_t RemoteXY_CONF[] =   // 207 bytes
  { 255,2,0,28,0,200,0,19,0,0,0,67,111,111,108,101,114,66,108,101,
  0,31,1,106,200,1,1,5,0,68,0,255,106,131,55,8,31,1,177,135,
  94,15,12,116,32,208,178,208,190,208,183,208,180,0,116,32,208,178,209,133,
  208,190,208,180,0,116,32,208,178,209,139,209,133,208,190,208,180,0,108,32,
  208,178,208,190,208,180,208,176,32,208,187,209,135,92,47,49,48,0,119,32,
  208,154,208,178,209,130,46,209,135,42,49,48,0,208,159,208,190,208,188,208,
  191,208,176,32,208,187,92,47,209,135,0,208,146,208,181,208,189,209,130,208,
  184,208,187,209,143,209,130,208,190,209,128,32,37,0,4,32,135,74,10,128,
  2,26,4,32,150,74,10,128,2,26,129,2,137,19,7,0,17,208,155,46,
  209,135,208,176,209,129,0,129,1,152,28,7,0,17,208,158,208,177,208,180,
  209,131,208,178,32,37,0 };
  
// структура определяет все переменные и события вашего интерфейса управления 
struct {
    // input variables
    int8_t pomp; // oт 0 до 100
    int8_t fan; // oт 0 до 100

    // output variables
    float tempset;
    float tempin;
    float tempou;
    float water;
    float power;
    float pompset;
    float fanset;

    // other variable
    uint8_t connect_flag;  // =1 if wire connected, else =0
} RemoteXY;   
#pragma pack(pop)

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "config.h"
#include "log.h"
#include "fan.h"
#include "pump.h"
#include "DS18B20.h"
#include "flow.h"

//Статус соединения
bool lastConnectionStateXY = false;

// Локальные переменные для хранения предыдущих значений
static int8_t lastFanPower = 0;
static int8_t lastPumpPower = 0;


// Инициализация RemoteXY
void setupRemoteXY() {
    printlnBoth("Инициализация RemoteXY...");
    
    // RemoteXY автоматически инициализируется при первом вызове RemoteXY_Handler()
    // Установка начальных значений
    RemoteXY.fan = 0;
    RemoteXY.pomp = 0;
    RemoteXY.tempset = 0.0;  // Уставка температуры
    RemoteXY.tempin = 0.0;
    RemoteXY.tempou = 0.0;
    RemoteXY.water = 0.0;
    RemoteXY.power = 0.0;
    RemoteXY.pompset = 0.0;
    RemoteXY.fanset = 0.0;
    
    printlnBoth("RemoteXY инициализирован");
    printfBoth("Имя Bluetooth: %s\n", REMOTEXY_BLUETOOTH_NAME);
    printfBoth("Пароль доступа: %s\n", REMOTEXY_ACCESS_PASSWORD);
}

// Обновление данных в интерфейсе
void updateRemoteXYData() {
    // Обновляем текущие значения вентилятора и помпы
    RemoteXY.fanset = (float)getFanPower();
    RemoteXY.pompset = map((float)getPompPower(),0,1023,0,100);
    
    // Обновляем данные с датчиков температуры DS18B20
    if (sensorCount > 0) {
        sensors.requestTemperatures();
        for (int i = 0; i < temperatureSensorCount; i++) {
          if (temperatureSensors[i].valid) {
              float tmpp = 0.0;
              if (temperatureSensors[i].valid){
                tmpp = temperatureSensors[i].value;
              }
              if (temperatureSensors[i].name=="air") {
                RemoteXY.tempset = tmpp; 
              } else if (temperatureSensors[i].name=="wtin") {
                RemoteXY.tempin = tmpp;
              } else if (temperatureSensors[i].name=="wtou") {
                RemoteXY.tempou = tmpp;
              } else if (temperatureSensors[i].name=="airou") {
                //RemoteXY.tempin
              } else if (temperatureSensors[i].name=="top") {  
                //RemoteXY.tempin
              } else if (temperatureSensors[i].name=="cube") {  
                //RemoteXY.tempin
              }
          }
        }

    } else {
        // Демо-данные если датчиков нет
        static uint32_t lastTempUpdate = 0;
        if (millis() - lastTempUpdate > 3000) {
            RemoteXY.tempset = 20.0 + (rand() % 10) / 10.0;
            RemoteXY.tempin = 20.0 + (rand() % 50) / 10.0;
            RemoteXY.tempou = 20.0 + (rand() % 100) / 10.0;
            lastTempUpdate = millis();
        }
    }
    
    // Расход воды (из данных датчика потока)
    RemoteXY.water = 0.0;
    
    // Мощность (расчетная на основе установленных мощностей)
    RemoteXY.power = 0.0;
}

// Обработка команд от RemoteXY
void processRemoteXYCommands() {
    // Обработка изменения мощности вентилятора
    if (RemoteXY.fan != lastFanPower) {
        //setFanPower(RemoteXY.fan);
        lastFanPower = RemoteXY.fan;
        //printfBoth("RemoteXY: Установлена мощность вентилятора %d%%\n", RemoteXY.fan);
        //sysLog("RemoteXY: Вентилятор установлен на " + String(RemoteXY.fan) + "%");
        CommandMessage cmd;
        String scmd = "fan "+String(RemoteXY.fan);
        strncpy(cmd.source, "rxy", sizeof(cmd.source));
        strncpy(cmd.command, scmd.c_str(), sizeof(cmd.command));
        xQueueSend(commandQueue, &cmd, portMAX_DELAY);
    }
    
    // Обработка изменения мощности помпы
    if (RemoteXY.pomp != lastPumpPower) {
        lastPumpPower = RemoteXY.pomp;
        //printfBoth("RemoteXY: Установлена мощность помпы %d%%\n", RemoteXY.pomp);
        //sysLog("RemoteXY: Помпа установлена на " + String(RemoteXY.pomp) + "%");
        
        // Преобразуем проценты в ШИМ (0-100% -> 0-1023)
        int pwmValue = map(RemoteXY.pomp, 0, 100, 0, 1023);
        CommandMessage cmd;
        String scmd = "pomp "+String(pwmValue);
        strncpy(cmd.source, "rxy", sizeof(cmd.source));
        strncpy(cmd.command, scmd.c_str(), sizeof(cmd.command));
        xQueueSend(commandQueue, &cmd, portMAX_DELAY);
    }
}

// Задача для обмена данными с RemoteXY
void remoteXYTask(void *parameter) {
    setupRemoteXY();
    printlnBoth("Задача RemoteXY запущена");
    while (true) {
        // Обработка RemoteXY - ВАЖНО: эта функция должна вызываться постоянно
        RemoteXY_Handler();
        // Обновляем данные в интерфейсе (только если подключен клиент)
        if (RemoteXY.connect_flag) {
            updateRemoteXYData();
            
        // Обрабатываем команды от пользователя
            processRemoteXYCommands();
        }
        // Выводим статус подключения при изменении
        if (RemoteXY.connect_flag != lastConnectionStateXY) {
            lastConnectionStateXY = RemoteXY.connect_flag;
            if (RemoteXY.connect_flag) {
                printlnBoth("RemoteXY: Клиент подключен");
                sysLog("RemoteXY клиент подключен");
            } else {
                printlnBoth("RemoteXY: Клиент отключен");
                sysLog("RemoteXY клиент отключен");
                
                // Сбрасываем значения при отключении
                lastFanPower = -1;
                lastPumpPower = -1;
            }
        }     
        vTaskDelay(pdMS_TO_TICKS(100)); // Обновляем каждые 100 мс
    }
}

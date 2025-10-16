#include "level.h"
#include "config.h"
#include "log.h"

// Переменные для датчика уровня воды
volatile bool waterLevelLow = false;
volatile uint32_t lastLevelChangeTime = 0;
volatile bool lastLevelState = false;

// Задача для отслеживания уровня воды
void waterLevelTask(void *parameter) {
    printlnBoth("Создаем задачу waterLevelTask");
    // Инициализация пина уровня воды
    pinMode(PINLEVEL, INPUT_PULLDOWN);
    
    // Читаем начальное состояние
    lastLevelState = digitalRead(PINLEVEL);
    waterLevelLow = !lastLevelState; // LOW = низкий уровень
    
    // printlnBoth("Датчик уровня воды инициализирован");
    // printfBoth("Пин: %d, Режим: INPUT_PULLDOWN\n", PINLEVEL);
    // printfBoth("Начальное состояние: %s\n", lastLevelState ? "HIGH" : "LOW");
    // printfBoth("Начальный статус уровня: %s\n", waterLevelLow ? "НИЗКИЙ" : "НОРМАЛЬНЫЙ");
    
    while (true) {
        bool currentLevel = digitalRead(PINLEVEL);
        
        // Проверяем изменение состояния
        if (currentLevel != lastLevelState) {
            lastLevelState = currentLevel;
            waterLevelLow = !currentLevel; // LOW = низкий уровень
            lastLevelChangeTime = millis();
            
            // Выводим сообщение об изменении уровня
            if (waterLevelLow) {
                printlnBoth("ВНИМАНИЕ: Обнаружен низкий уровень воды!");
                sysLog("Обнаружен низкий уровень воды");
            } else {
                printlnBoth("Уровень воды восстановлен до нормального");
                sysLog("Уровень воды восстановлен до нормального");
            }
            
            printfBoth("Состояние датчика: %s\n", currentLevel ? "HIGH" : "LOW");
            printfBoth("Статус уровня: %s\n", waterLevelLow ? "НИЗКИЙ" : "НОРМАЛЬНЫЙ");
        }
        
        vTaskDelay(pdMS_TO_TICKS(100)); // Проверяем каждые 100 мс
    }
}
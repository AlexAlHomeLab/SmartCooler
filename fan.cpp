#include "fan.h"
#include "config.h"
#include "log.h"

// ОПРЕДЕЛЕНИЯ глобальных переменных для управления вентилятором
volatile int fanPower = 0;
volatile bool zeroCrossDetected = false;

// Обработчик прерывания детектора нуля
void IRAM_ATTR zeroCrossISR() {
    zeroCrossDetected = true;
    digitalWrite(PINDIM, LOW);
}

// Настройка управления вентилятором
void setupFanControl() {
    // Настройка пинов
    pinMode(PINZERO, INPUT_PULLUP);
    pinMode(PINDIM, OUTPUT);
    digitalWrite(PINDIM, LOW);
    
    // Настройка прерываний
    attachInterrupt(digitalPinToInterrupt(PINZERO), zeroCrossISR, RISING);
    
    printlnBoth("Управление вентилятором инициализировано");
    printfBoth("Пин детектора нуля: %d\n", PINZERO);
    printfBoth("Пин управления диммером: %d\n", PINDIM);
    printfBoth("Диапазон мощности: 0-100%%\n");
}

// Функция управления симистором
void controlFan() {
    if (zeroCrossDetected) {
        if (fanPower == 0) {
            // Выключено - ничего не делаем
        } 
        else if (fanPower == 100) {
            // Полная мощность - включаем сразу
            digitalWrite(PINDIM, HIGH);
            delayMicroseconds(50);
            digitalWrite(PINDIM, LOW);
        } 
        else {
            // Регулировка мощности (обратное отображение)
            int delay_time = map(fanPower, 0, 100, 8000, 100);
            delayMicroseconds(delay_time);
            digitalWrite(PINDIM, HIGH);
            delayMicroseconds(50);
            digitalWrite(PINDIM, LOW);
        }
        zeroCrossDetected = false;
    }
}

// Установка мощности вентилятора (0-100%)
void setFanPower(int power) {
    if (power < 0) power = 0;
    if (power > 100) power = 100;
    
    fanPower = power;
    
    //printfBoth("Мощность вентилятора установлена: %d%%\n", power);
    sysLog("Установлена мощность вентилятора: " + String(power) + "%");
}

// Получение текущей мощности вентилятора
int getFanPower() {
    return fanPower;
}

// Диагностика состояния вентилятора
void fanDiagnostics() {
    printfBoth("=== ДИАГНОСТИКА ВЕНТИЛЯТОРА ===\n");
    printfBoth("Текущая мощность: %d%%\n", fanPower);
    printfBoth("Обнаружен ноль: %s\n", zeroCrossDetected ? "ДА" : "НЕТ");
    printfBoth("Пин %d: %s\n", PINZERO, digitalRead(PINZERO) ? "HIGH" : "LOW");
    printfBoth("Пин %d: %s\n", PINDIM, digitalRead(PINDIM) ? "HIGH" : "LOW");
}

// Задача для управления вентилятором
void fanControlTask(void *parameter) {
    printlnBoth("Создаем задачу fanControlTask");
    while (true) {
        controlFan(); // Управление симистором
        vTaskDelay(pdMS_TO_TICKS(1)); // Короткая задержка
    }
}

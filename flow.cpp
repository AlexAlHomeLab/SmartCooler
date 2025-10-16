#include "flow.h"
#include "config.h"
#include "log.h"

// Инициализация глобальных переменных (определения)
float flowData[ARRAY_SIZE] = {0};
volatile uint32_t pulseCount = 0;
volatile uint64_t lastPulseTime = 0;
volatile uint64_t pulseIntervals = 0;
volatile uint32_t validPulses = 0;
volatile uint32_t measurementPulseCount = 0;
portMUX_TYPE timerMux = portMUX_INITIALIZER_UNLOCKED;

// Сохранение счетчика тестов
void saveTestCounter() {
    if (!spiffsInitialized) return;
    
    File counterFile = SPIFFS.open("/test_counter.txt", "w");
    if (counterFile) {
        counterFile.println(testCounter);
        counterFile.close();
    }
}

// Сохранение массива данных
void saveDataArray() {
    if (!spiffsInitialized) return;
    
    String filename = "/test_" + String(testCounter) + "_data.csv";
    File dataFile = SPIFFS.open(filename, "w");
    
    if (!dataFile) {
        printlnBoth("Ошибка создания файла данных!");
        sysLog("ОШИБКА: Не удалось создать файл данных " + filename);
        return;
    }
    
    // Заголовок CSV
    dataFile.println("PWM,Flow_l_min");
    
    // Данные
    for (int i = 0; i <= 1023; i++) {
        if (flowData[i] > 0.001f) {
            dataFile.printf("%d,%.4f\n", i, flowData[i]);
        }
    }
    
    dataFile.close();
    printfBoth("Данные сохранены в файл: %s\n", filename.c_str());
    logToFile("Сохранен файл данных: " + filename);
    sysLog("Сохранен файл данных: " + filename);
}

// Сохранение таблицы пропорционального управления
void saveProportionalTable() {
    if (!spiffsInitialized) return;
    
    String filename = "/test_" + String(testCounter) + "_table.csv";
    File tableFile = SPIFFS.open(filename, "w");
    
    if (!tableFile) {
        printlnBoth("Ошибка создания файла таблицы!");
        sysLog("ОШИБКА: Не удалось создать файл таблицы " + filename);
        return;
    }
    
    // Заголовок CSV
    tableFile.println("Percentage,PWM,Flow_l_min");
    
    // Находим рабочий диапазон ШИМ
    int minPWM = 1024;
    int maxPWM = 0;
    float minFlow = 9999.0f;
    float maxFlow = 0.0f;
    
    for (int i = 0; i <= 1023; i++) {
        if (flowData[i] > 0.001f) {
            if (i < minPWM) minPWM = i;
            if (i > maxPWM) maxPWM = i;
            if (flowData[i] < minFlow) minFlow = flowData[i];
            if (flowData[i] > maxFlow) maxFlow = flowData[i];
        }
    }
    
    if (minPWM > maxPWM) {
        tableFile.close();
        return;
    }
    
    // Сохраняем таблицу с шагом 1%
    for (int percent = 0; percent <= 100; percent++) {
        float targetFlow = minFlow + (maxFlow - minFlow) * (percent / 100.0f);
        
        // Ищем ближайшее значение ШИМ к целевому расходу
        int bestPWM = minPWM;
        float bestDiff = 9999.0f;
        float bestFlow = 0.0f;
        
        for (int pwm = minPWM; pwm <= maxPWM; pwm++) {
            if (flowData[pwm] > 0.001f) {
                float diff = fabs(flowData[pwm] - targetFlow);
                if (diff < bestDiff) {
                    bestDiff = diff;
                    bestPWM = pwm;
                    bestFlow = flowData[pwm];
                }
            }
        }
        
        tableFile.printf("%d,%d,%.4f\n", percent, bestPWM, bestFlow);
    }
    
    tableFile.close();
    printfBoth("Таблица сохранена в файл: %s\n", filename.c_str());
    logToFile("Сохранен файл таблицы: " + filename);
    sysLog("Сохранен файл таблицы: " + filename);
}

// Обработчик прерывания для счетчика воды
void IRAM_ATTR flowSensorISR() {
    portENTER_CRITICAL_ISR(&timerMux);
    uint64_t currentTime = micros();
    
    // Проверяем минимальный интервал для всех импульсов, кроме первого
    if (lastPulseTime > 0) {
        uint64_t interval = currentTime - lastPulseTime;
        if (interval < MIN_PULSE_INTERVAL) {
            // Слишком короткий интервал - игнорируем импульс
            portEXIT_CRITICAL_ISR(&timerMux);
            return;
        }
    }
    
    // Импульс валидный - обрабатываем
    if (lastPulseTime > 0) {
        uint64_t interval = currentTime - lastPulseTime;
        if (interval < 10000000) { // Максимальный интервал 10 секунд
            pulseIntervals += interval;
            validPulses++;
        }
    }
    
    pulseCount++;
    measurementPulseCount++;
    lastPulseTime = currentTime;
    portEXIT_CRITICAL_ISR(&timerMux);
}

// Функция проверки наличия импульсов
bool hasFlowPulses(uint32_t previousCount) {
    portENTER_CRITICAL(&timerMux);
    bool hasPulses = (pulseCount > previousCount);
    portEXIT_CRITICAL(&timerMux);
    return hasPulses;
}

// ПРАВИЛЬНАЯ функция расчета расхода воды на основе количества импульсов за время
float calculateFlowRate(uint32_t measurementTimeMs, uint32_t pulseCountDuringMeasurement) {
    if (measurementTimeMs == 0 || pulseCountDuringMeasurement == 0) {
        return 0.0f;
    }
    
    // Расчет расхода на основе количества импульсов за время измерения
    // flowRate (л/мин) = (импульсы * мл/импульс * 60000) / (время_измерения_мс * 1000)
    float flowRate = (pulseCountDuringMeasurement * ML_PER_PULSE * 60000.0f) / (measurementTimeMs * 1000.0f);
    
    return flowRate;
}

// Функция создания таблицы пропорциональной регулировки с шагом 1%
void createProportionalTable() {
    printlnBoth("\n=== ТАБЛИЦА ПРОПОРЦИОНАЛЬНОЙ РЕГУЛИРОВКИ (шаг 1%) ===");
    printlnBoth("Процент\tШИМ\tРасход (л/мин)");
    printlnBoth("-----------------------------------");
    
    // Находим рабочий диапазон ШИМ
    int minPWM = 1024;
    int maxPWM = 0;
    float minFlow = 9999.0f;
    float maxFlow = 0.0f;
    
    for (int i = 0; i <= 1023; i++) {
        if (flowData[i] > 0.001f) { // Игнорируем очень маленькие значения
            if (i < minPWM) minPWM = i;
            if (i > maxPWM) maxPWM = i;
            if (flowData[i] < minFlow) minFlow = flowData[i];
            if (flowData[i] > maxFlow) maxFlow = flowData[i];
        }
    }
    
    if (minPWM > maxPWM) {
        printlnBoth("Нет данных о потоке для создания таблицы!");
        return;
    }
    
    printfBoth("Диапазон расхода: %.4f - %.4f л/мин\n", minFlow, maxFlow);
    printfBoth("Диапазон ШИМ: %d - %d\n", minPWM, maxPWM);
    printlnBoth("-----------------------------------");
    
    // Создаем таблицу с шагом 1%
    for (int percent = 0; percent <= 100; percent++) {
        float targetFlow = minFlow + (maxFlow - minFlow) * (percent / 100.0f);
        
        // Ищем ближайшее значение ШИМ к целевому расходу
        int bestPWM = minPWM;
        float bestDiff = 9999.0f;
        float bestFlow = 0.0f;
        
        for (int pwm = minPWM; pwm <= maxPWM; pwm++) {
            if (flowData[pwm] > 0.001f) {
                float diff = fabs(flowData[pwm] - targetFlow);
                if (diff < bestDiff) {
                    bestDiff = diff;
                    bestPWM = pwm;
                    bestFlow = flowData[pwm];
                }
            }
        }
        
        printfBoth("%d%%\t%d\t%.4f\n", percent, bestPWM, bestFlow);
    }
}
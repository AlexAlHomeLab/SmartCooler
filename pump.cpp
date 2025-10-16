#include "pump.h"
#include "config.h"
#include "log.h"
#include "files.h"
#include "flow.h"

// Локальные переменные для управления тестом
static bool pumpTestStarted = false;
static bool pumpWaitingForCommand = true;
volatile int pompPower = 0;

// Настройка ШИМ с использованием LEDC (10 бит)
void setupPWM() {
    // Настройка таймера ШИМ - 10 БИТ!
    ledc_timer_config_t timer_config = {
        .speed_mode = LEDC_HIGH_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT, // 10 бит = 0-1023
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 25000, // 25 kHz
        .clk_cfg = LEDC_AUTO_CLK
    };
    ledc_timer_config(&timer_config);
    
    // Настройка канала ШИМ
    ledc_channel_config_t channel_config = {
        .gpio_num = PUMP_PIN,
        .speed_mode = LEDC_HIGH_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0
    };
    ledc_channel_config(&channel_config);
}

// Установка значения ШИМ (0-1023)
void setPWM(int value) {
    if (value < 0) value = 0;
    if (value > 1023) value = 1023;
    pompPower = value;
    ledc_set_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0, value);
    ledc_update_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0);
}

int getPompPower(){
    return pompPower;
}
// Настройка управления помпой
void setupPumpControl() {
    // Настройка ШИМ для помпы
    setupPWM();
    
    // Настройка пина счетчика воды
    pinMode(PINFLOW, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PINFLOW), flowSensorISR, FALLING);
    
    printlnBoth("Управление помпой инициализировано");
    printfBoth("Пин помпы: %d\n", PUMP_PIN);
    printfBoth("Пин датчика потока: %d\n", PINFLOW);
    printfBoth("Частота ШИМ: 25 kHz, Разрядность: 10 бит\n");
}

// Запуск теста помпы
void startPumpTest() {
    pumpTestStarted = true;
    pumpWaitingForCommand = false;
}

// Остановка теста помпы
void stopPumpTest() {
    pumpTestStarted = false;
    pumpWaitingForCommand = true;
    setPWM(0); // Выключаем помпу
}

// Проверка статуса теста
bool isTestRunning() {
    return pumpTestStarted;
}

// Задача для управления помпой и сбора данных
void pumpControlTask(void *parameter) {
    while (true) {
        if (pumpTestStarted) {
            // Логируем начало теста
            sysLog("Начало теста помпы №" + String(testCounter + 1));
            
            testCounter++;
            printfBoth("Начало теста помпы №%d...\n", testCounter);
            printlnBoth("ШИМ уменьшается от 1023 до 0");
            printlnBoth("Интервал измерения: 1 секунда на каждое значение ШИМ");
            printfBoth("Режим вывода: %s\n", verboseMode ? "подробный" : "краткий");
            
            // ПЕРВЫЙ ЗАПУСК С ШИМ 1023 (МАКСИМУМ)
            setPWM(1023);
            vTaskDelay(pdMS_TO_TICKS(1000));
            
            bool flowWasDetected = false;
            bool firstFlowDetected = false;
            int flowStartPWM = -1;
            
            // Основной цикл тестирования - ОТ БОЛЬШЕГО К МЕНЬШЕМУ
            for (int pwmValue = 1023; pwmValue >= 0; pwmValue--) {
                if (!pumpTestStarted) {
                    printlnBoth("Тест помпы прерван командой!");
                    sysLog("Тест помпы прерван командой");
                    break;
                }
                
                // Установка ШИМ
                setPWM(pwmValue);
                
                // Сброс счетчиков перед измерением
                portENTER_CRITICAL(&timerMux);
                uint32_t startPulseCount = pulseCount;
                pulseIntervals = 0;
                validPulses = 0;
                measurementPulseCount = 0;
                lastPulseTime = 0;
                portEXIT_CRITICAL(&timerMux);
                
                // Ожидание стабилизации потока
                vTaskDelay(pdMS_TO_TICKS(STABILIZATION_MS));
                
                // Проверка наличия импульсов в течение таймаута
                bool flowDetected = false;
                uint32_t flowCheckStart = millis();
                
                while ((millis() - flowCheckStart) < NO_FLOW_TIMEOUT_MS) {
                    if (hasFlowPulses(startPulseCount)) {
                        flowDetected = true;
                        if (!firstFlowDetected) {
                            firstFlowDetected = true;
                            flowStartPWM = pwmValue;
                            if (verboseMode) {
                                printfBoth(">>> Первый поток обнаружен при ШИМ: %d\n", pwmValue);
                            }
                        }
                        flowWasDetected = true;
                        break;
                    }
                    vTaskDelay(pdMS_TO_TICKS(50));
                }
                
                if (!flowDetected) {
                    // Нет импульсов - записываем 0 и быстро переходим к следующему значению
                    flowData[pwmValue] = 0.0f;
                    
                    // Если ранее уже был поток, а сейчас нет - выводим информацию о пороге
                    if (flowWasDetected) {
                        flowWasDetected = false;
                        if (verboseMode) {
                            printfBoth(">>> Порог отключения: ШИМ %d - поток прекратился\n", pwmValue + 1);
                        }
                        
                        // После обнаружения порога отключения можно ускорить тест
                        if (pwmValue < flowStartPWM - 100) {
                            if (verboseMode) {
                                printfBoth(">>> Пропуск оставшихся %d значений ШИМ\n", pwmValue);
                            }
                            while (pwmValue >= 0) {
                                flowData[pwmValue] = 0.0f;
                                pwmValue--;
                            }
                            break;
                        }
                    }
                    
                    continue;
                }
                
                // Если импульсы есть - измеряем в течение 1 секунды
                uint32_t measurementStart = millis();
                vTaskDelay(pdMS_TO_TICKS(TEST_DURATION_MS));
                uint32_t measurementTime = millis() - measurementStart;
                
                // Получаем количество импульсов за время измерения
                portENTER_CRITICAL(&timerMux);
                uint32_t pulsesDuringMeasurement = measurementPulseCount;
                portEXIT_CRITICAL(&timerMux);
                
                // Расчет расхода на основе количества импульсов за время
                float avgFlowRate = calculateFlowRate(measurementTime, pulsesDuringMeasurement);
                flowData[pwmValue] = avgFlowRate;
                
                // Вывод информации только в подробном режиме
                if (verboseMode) {
                    printfBoth("ШИМ %d: расход = %.4f л/мин", pwmValue, avgFlowRate);
                    printfBoth(" [Импульсов: %d за %d мс]", pulsesDuringMeasurement, measurementTime);
                    printlnBoth("");
                }
                
                // Короткая задержка перед следующим шагом
                vTaskDelay(pdMS_TO_TICKS(10));
            }
            
            // Выключение помпы
            setPWM(0);
            
            // Сохранение результатов
            if (spiffsInitialized) {
                saveDataArray();
                saveProportionalTable();
                saveTestCounter();
            }
            
            // Вывод ТОЛЬКО таблицы пропорционального управления
            printfBoth("\n=== ТЕСТ ПОМПЫ №%d ЗАВЕРШЕН ===\n", testCounter);
            
            int measurementsWithFlow = 0;
            int minPWMWithFlow = 1024;
            int maxPWMWithFlow = 0;
            float maxFlowRate = 0.0f;
            int maxFlowPWM = 0;
            
            // Собираем статистику
            for (int i = 1023; i >= 0; i--) {
                if (flowData[i] > 0.001f) {
                    measurementsWithFlow++;
                    if (i < minPWMWithFlow) minPWMWithFlow = i;
                    if (i > maxPWMWithFlow) maxPWMWithFlow = i;
                    if (flowData[i] > maxFlowRate) {
                        maxFlowRate = flowData[i];
                        maxFlowPWM = i;
                    }
                }
            }
            
            // Вывод краткой статистики
            printfBoth("Рабочий диапазон ШИМ: %d - %d\n", minPWMWithFlow, maxPWMWithFlow);
            printfBoth("Максимальный расход: %.4f л/мин при ШИМ %d\n", maxFlowRate, maxFlowPWM);
            printfBoth("Всего измерений с потоком: %d из 1024\n", measurementsWithFlow);
            
            // Создаем таблицу пропорциональной регулировки
            createProportionalTable();
            
            printlnBoth("\nТест помпы завершен! Ожидание новой команды 'test'");
            
            // Логируем завершение теста
            sysLog("Тест помпы №" + String(testCounter) + " завершен");
            
            pumpTestStarted = false;
            pumpWaitingForCommand = true;
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
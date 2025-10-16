#include "menu.h"
#include "sys.h"
#include "config.h"
#include "log.h"
#include "SPIFFS.h"

int buttonstate=0;
// Задача для обработки кнопки
void buttonTask(void *parameter) {
    pinMode(PINBUTTON, INPUT_PULLDOWN);
    
    for (;;) {
        buttonstate = digitalRead(PINBUTTON);
        
        // // Обнаружение нажатия (низкий уровень при INPUT_PULLUP)
        // if (reading == LOW && lastButtonState == HIGH) {
        //     if ((millis() - lastDebounceTime) > debounceDelay) {
        //         switchMode();
        //         lastDebounceTime = millis();
        //     }
        // }
        
        // lastButtonState = reading;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
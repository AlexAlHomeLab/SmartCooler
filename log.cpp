#include "log.h"
#include "config.h"

// Функция для вывода в Serial и Bluetooth
void printBoth(const String &message) {
    Serial.print(message);
    if (SerialBT.hasClient()) {
        SerialBT.print(message);
    }
}

void printlnBoth(const String &message) {
    Serial.println(message);
    if (SerialBT.hasClient()) {
        SerialBT.println(message);
    }
}

void printfBoth(const char *format, ...) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    
    Serial.print(buffer);
    if (SerialBT.hasClient()) {
        SerialBT.print(buffer);
    }
}

// Получение времени в формате для лога
String getLogTime() {
    uint32_t uptime = millis();
    uint32_t days = uptime / 86400000;
    uptime %= 86400000;
    uint32_t hours = uptime / 3600000;
    uptime %= 3600000;
    uint32_t minutes = uptime / 60000;
    uptime %= 60000;
    uint32_t seconds = uptime / 1000;
    uint32_t milliseconds = uptime % 1000;
    
    char timeBuffer[64];
    snprintf(timeBuffer, sizeof(timeBuffer), "[%02lu:%02lu:%02lu:%02lu.%03lu]", 
             days, hours, minutes, seconds, milliseconds);
    return String(timeBuffer);
}

// Получение времени работы в читаемом формате
String getUptimeString() {
    uint32_t uptime = millis();
    uint32_t days = uptime / 86400000;
    uptime %= 86400000;
    uint32_t hours = uptime / 3600000;
    uptime %= 3600000;
    uint32_t minutes = uptime / 60000;
    uptime %= 60000;
    uint32_t seconds = uptime / 1000;
    
    char uptimeBuffer[64];
    if (days > 0) {
        snprintf(uptimeBuffer, sizeof(uptimeBuffer), "%luд %luч %luм %luс", days, hours, minutes, seconds);
    } else if (hours > 0) {
        snprintf(uptimeBuffer, sizeof(uptimeBuffer), "%luч %luм %luс", hours, minutes, seconds);
    } else if (minutes > 0) {
        snprintf(uptimeBuffer, sizeof(uptimeBuffer), "%luм %luс", minutes, seconds);
    } else {
        snprintf(uptimeBuffer, sizeof(uptimeBuffer), "%luс", seconds);
    }
    return String(uptimeBuffer);
}

// Логирование в файл log.txt
void logToFile(const String &message) {
    if (!spiffsInitialized) return;
    
    File logFile = SPIFFS.open("/log.txt", "a");
    if (logFile) {
        logFile.print(getLogTime());
        logFile.print(" ");
        logFile.println(message);
        logFile.close();
    }
}

// Логирование системных событий в syslog.txt
void sysLog(const String &message) {
    if (!spiffsInitialized) return;
    
    File syslogFile = SPIFFS.open("/syslog.txt", "a");
    if (syslogFile) {
        syslogFile.print(getLogTime());
        syslogFile.print(" ");
        syslogFile.println(message);
        syslogFile.close();
    }
}

// Логирование команд в syslog.txt
void logCommand(const String &source, const String &command) {
    if (!spiffsInitialized) return;
    
    File syslogFile = SPIFFS.open("/syslog.txt", "a");
    if (syslogFile) {
        syslogFile.print(getLogTime());
        syslogFile.print(" [CMD] ");
        syslogFile.print(source);
        syslogFile.print(": ");
        syslogFile.println(command);
        syslogFile.close();
    }
}
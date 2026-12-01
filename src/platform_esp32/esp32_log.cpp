// ABOUTME: ESP32 Serial logging with level prefixes
// ABOUTME: Filters messages below the configured minimum level
#include "src/platform_esp32/esp32_log.h"

namespace bindicator {

Esp32Log::Esp32Log(LogLevel minLevel)
    : minLevel_(minLevel) {}

void Esp32Log::log(LogLevel level, const char* tag, const char* message) {
    if (level < minLevel_) return;
    Serial.printf("[%s] %s: %s\n", levelStr(level), tag, message);
}

const char* Esp32Log::levelStr(LogLevel level) const {
    switch (level) {
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO:  return "INFO";
        case LogLevel::WARN:  return "WARN";
        case LogLevel::ERROR: return "ERROR";
        default:              return "?";
    }
}

}  // namespace bindicator

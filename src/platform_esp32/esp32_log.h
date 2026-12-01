// ABOUTME: ESP32 logging via Serial.printf with level filtering
// ABOUTME: Replaces scattered Serial.println calls with structured logging
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_LOG_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_LOG_H

#include <Arduino.h>
#include "src/platform/log.h"

namespace bindicator {

class Esp32Log : public Log {
public:
    explicit Esp32Log(LogLevel minLevel = LogLevel::DEBUG);

    void log(LogLevel level, const char* tag, const char* message) override;

private:
    LogLevel minLevel_;

    const char* levelStr(LogLevel level) const;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_LOG_H

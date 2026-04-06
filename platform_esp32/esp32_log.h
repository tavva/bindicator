// ABOUTME: ESP32 logging via Serial.printf with level filtering
// ABOUTME: Replaces scattered Serial.println calls with structured logging
#pragma once

#include <Arduino.h>
#include "platform/log.h"

class Esp32Log : public Log {
public:
    explicit Esp32Log(LogLevel minLevel = LogLevel::DEBUG);

    void log(LogLevel level, const char* tag, const char* message) override;

private:
    LogLevel minLevel_;

    const char* levelStr(LogLevel level) const;
};

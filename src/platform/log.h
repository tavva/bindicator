// ABOUTME: Abstract logging interface replacing scattered Serial.println calls
// ABOUTME: ESP32 writes to Serial; simulator writes to stderr or log panel
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_LOG_H
#define BINDICATOR_SRC_PLATFORM_LOG_H

namespace bindicator {

enum class LogLevel { DEBUG, INFO, WARN, ERROR };

class Log {
public:
    virtual void log(LogLevel level, const char* tag, const char* message) = 0;
    virtual ~Log() = default;

    void debug(const char* tag, const char* msg) { log(LogLevel::DEBUG, tag, msg); }
    void info(const char* tag, const char* msg)  { log(LogLevel::INFO, tag, msg); }
    void warn(const char* tag, const char* msg)  { log(LogLevel::WARN, tag, msg); }
    void error(const char* tag, const char* msg) { log(LogLevel::ERROR, tag, msg); }
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_LOG_H

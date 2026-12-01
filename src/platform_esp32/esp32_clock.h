// ABOUTME: ESP32 clock wrapping NTP time sync and system time functions
// ABOUTME: Translates common IANA timezone names to POSIX TZ strings for newlib
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_CLOCK_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_CLOCK_H

#include <Arduino.h>
#include <string>
#include "src/platform/clock.h"

namespace bindicator {

class Esp32Clock : public Clock {
public:
    time_t now() override;
    LocalTime localNow() override;
    uint32_t millis() override;
    void syncTime() override;
    void setTimezone(const std::string& tz) override;
    int utcOffsetSeconds() override;

private:
    static const int NTP_SYNC_RETRIES = 5;
    static const int NTP_BASE_DELAY_MS = 1000;

    std::string posixTz_ = "GMT0BST,M3.5.0/1,M10.5.0";

    static std::string toPosixTz(const std::string& tz);
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_CLOCK_H

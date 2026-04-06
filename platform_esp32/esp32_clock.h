// ABOUTME: ESP32 clock wrapping NTP time sync and system time functions
// ABOUTME: Ported from time_manager's configTime/getLocalTime usage
#pragma once

#include <Arduino.h>
#include "platform/clock.h"

class Esp32Clock : public Clock {
public:
    time_t now() override;
    LocalTime localNow() override;
    uint32_t millis() override;
    void syncTime() override;
    void setTimezone(const std::string& tz) override;

private:
    static const int NTP_SYNC_RETRIES = 5;
    static const int NTP_BASE_DELAY_MS = 1000;
};

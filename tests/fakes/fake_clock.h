// ABOUTME: Manually controlled clock for deterministic time-dependent tests
// ABOUTME: Supports setting both UTC epoch and local time independently
#pragma once

#include "platform/clock.h"

class FakeClock : public Clock {
public:
    time_t utcTime = 0;
    LocalTime local = {0, 0, 2024, 1, 1};
    uint32_t monotonicMs = 0;
    std::string tz;

    time_t now() override { return utcTime; }
    LocalTime localNow() override { return local; }
    uint32_t millis() override { return monotonicMs; }
    void syncTime() override {}
    void setTimezone(const std::string& timezone) override { tz = timezone; }

    void advanceMs(uint32_t ms) { monotonicMs += ms; utcTime += ms / 1000; }
    void setLocalHour(int hour) { local.hour = hour; }
};

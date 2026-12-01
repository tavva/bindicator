// ABOUTME: Manually controlled clock for deterministic time-dependent tests
// ABOUTME: Supports setting UTC epoch, local date/time, and UTC offset independently
#pragma once

#include "src/platform/clock.h"

namespace bindicator {

class FakeClock : public Clock {
public:
    time_t utcTime = 0;
    LocalTime local = {0, 0, 2026, 4, 5};
    uint32_t monotonicMs = 0;
    std::string tz;
    int offsetSeconds = 0;
    int syncCount = 0;

    time_t now() override { return utcTime; }
    LocalTime localNow() override { return local; }
    uint32_t millis() override { return monotonicMs; }
    void syncTime() override { syncCount++; }
    void setTimezone(const std::string& timezone) override { tz = timezone; }
    int utcOffsetSeconds() override { return offsetSeconds; }

    void advanceMs(uint32_t ms) { monotonicMs += ms; utcTime += ms / 1000; }
    void setLocalHour(int hour) { local.hour = hour; }
    void setLocalDate(int year, int month, int day, int hour = 0, int minute = 0) {
        local = {hour, minute, year, month, day};
    }
};

}  // namespace bindicator

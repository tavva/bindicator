// ABOUTME: Simulator clock using system time() and std::chrono for millis
// ABOUTME: setTimezone calls setenv("TZ",...); syncTime is a no-op
#pragma once

#include "platform/clock.h"
#include <chrono>

class SimClock : public Clock {
public:
    SimClock();

    time_t now() override;
    LocalTime localNow() override;
    uint32_t millis() override;
    void syncTime() override;
    void setTimezone(const std::string& tz) override;

private:
    std::chrono::steady_clock::time_point start_;
};

// ABOUTME: Simulator clock using system time() and std::chrono for millis
// ABOUTME: setTimezone calls setenv("TZ",...); syncTime is a no-op
#pragma once

#include "src/platform/clock.h"
#include <chrono>

namespace bindicator {

class SimClock : public Clock {
public:
    SimClock();

    time_t now() override;
    LocalTime localNow() override;
    uint32_t millis() override;
    void syncTime() override;
    void setTimezone(const std::string& tz) override;
    int utcOffsetSeconds() override;

private:
    std::chrono::steady_clock::time_point start_;
};

}  // namespace bindicator

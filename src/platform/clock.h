// ABOUTME: Abstract interface for wall clock, local time, and monotonic time
// ABOUTME: Tests inject a fake clock for deterministic time-dependent logic
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_CLOCK_H
#define BINDICATOR_SRC_PLATFORM_CLOCK_H

#include <cstdint>
#include <ctime>
#include <string>

namespace bindicator {

struct LocalTime {
    int hour;    // 0-23
    int minute;  // 0-59
    int year, month, day;
};

class Clock {
public:
    virtual time_t now() = 0;
    virtual LocalTime localNow() = 0;
    virtual uint32_t millis() = 0;
    virtual void syncTime() = 0;
    virtual void setTimezone(const std::string& tz) = 0;
    virtual int utcOffsetSeconds() { return 0; }
    virtual ~Clock() = default;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_CLOCK_H

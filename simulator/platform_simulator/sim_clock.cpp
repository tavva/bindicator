// ABOUTME: Simulator clock backed by the host OS time
// ABOUTME: millis() counts from process start using std::chrono
#include "sim_clock.h"
#include <cstdlib>

namespace bindicator {

SimClock::SimClock()
    : start_(std::chrono::steady_clock::now()) {}

time_t SimClock::now() {
    return time(nullptr);
}

LocalTime SimClock::localNow() {
    time_t t = time(nullptr);
    struct tm info = {};
    localtime_r(&t, &info);
    LocalTime lt = {};
    lt.hour   = info.tm_hour;
    lt.minute = info.tm_min;
    lt.year   = info.tm_year + 1900;
    lt.month  = info.tm_mon + 1;
    lt.day    = info.tm_mday;
    return lt;
}

uint32_t SimClock::millis() {
    auto elapsed = std::chrono::steady_clock::now() - start_;
    return static_cast<uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
}

void SimClock::syncTime() {
    // No-op — host clock is already in sync
}

void SimClock::setTimezone(const std::string& tz) {
    setenv("TZ", tz.c_str(), 1);
    tzset();
}

int SimClock::utcOffsetSeconds() {
    time_t t = time(nullptr);
    struct tm info = {};
    localtime_r(&t, &info);
    return static_cast<int>(info.tm_gmtoff);
}

}  // namespace bindicator

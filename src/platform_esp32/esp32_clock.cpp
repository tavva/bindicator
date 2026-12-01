// ABOUTME: ESP32 NTP time sync and local time queries
// ABOUTME: Uses configTzTime so NTP sync preserves timezone rules
#include "src/platform_esp32/esp32_clock.h"
#include <time.h>

namespace bindicator {

std::string Esp32Clock::toPosixTz(const std::string& tz) {
    if (tz == "Europe/London")        return "GMT0BST,M3.5.0/1,M10.5.0";
    if (tz == "Europe/Dublin")        return "IST-1GMT0,M10.5.0,M3.5.0/1";
    if (tz == "Europe/Paris" ||
        tz == "Europe/Berlin" ||
        tz == "Europe/Amsterdam" ||
        tz == "Europe/Madrid")        return "CET-1CEST,M3.5.0,M10.5.0/3";
    if (tz == "America/New_York")     return "EST5EDT,M3.2.0,M11.1.0";
    if (tz == "America/Chicago")      return "CST6CDT,M3.2.0,M11.1.0";
    if (tz == "America/Denver")       return "MST7MDT,M3.2.0,M11.1.0";
    if (tz == "America/Los_Angeles")  return "PST8PDT,M3.2.0,M11.1.0";
    if (tz == "Australia/Sydney")     return "AEST-10AEDT,M10.1.0,M4.1.0/3";
    if (tz == "Pacific/Auckland")     return "NZST-12NZDT,M9.5.0,M4.1.0/3";
    if (tz == "Asia/Tokyo")           return "JST-9";
    if (tz == "UTC" || tz == "Etc/UTC" || tz.empty()) return "UTC0";
    // Otherwise assume caller supplied a POSIX TZ string directly
    return tz;
}

time_t Esp32Clock::now() {
    return time(nullptr);
}

LocalTime Esp32Clock::localNow() {
    struct tm timeinfo;
    LocalTime lt = {};
    if (getLocalTime(&timeinfo, 10)) {
        lt.hour = timeinfo.tm_hour;
        lt.minute = timeinfo.tm_min;
        lt.year = timeinfo.tm_year + 1900;
        lt.month = timeinfo.tm_mon + 1;
        lt.day = timeinfo.tm_mday;
    }
    return lt;
}

uint32_t Esp32Clock::millis() {
    return ::millis();
}

void Esp32Clock::syncTime() {
    configTzTime(posixTz_.c_str(), "pool.ntp.org", "time.nist.gov");

    for (int retry = 0; retry < NTP_SYNC_RETRIES; retry++) {
        struct tm timeinfo;
        if (getLocalTime(&timeinfo, 2000)) {
            return;
        }
        if (retry < NTP_SYNC_RETRIES - 1) {
            int delayMs = NTP_BASE_DELAY_MS * (1 << retry);
            vTaskDelay(pdMS_TO_TICKS(delayMs));
        }
    }
}

void Esp32Clock::setTimezone(const std::string& tz) {
    posixTz_ = toPosixTz(tz);
    setenv("TZ", posixTz_.c_str(), 1);
    tzset();
}

int Esp32Clock::utcOffsetSeconds() {
    time_t nowSec = time(nullptr);
    struct tm localTm = {};
    struct tm gmTm = {};
    localtime_r(&nowSec, &localTm);
    gmtime_r(&nowSec, &gmTm);
    // Compute difference using mktime with isdst = 0 on both
    localTm.tm_isdst = 0;
    gmTm.tm_isdst = 0;
    time_t localAsEpoch = mktime(&localTm);
    time_t gmAsEpoch = mktime(&gmTm);
    return static_cast<int>(difftime(localAsEpoch, gmAsEpoch));
}

}  // namespace bindicator

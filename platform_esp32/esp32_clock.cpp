// ABOUTME: ESP32 NTP time sync and local time queries
// ABOUTME: Ported from time_manager with exponential backoff on sync failure
#include "platform_esp32/esp32_clock.h"
#include <time.h>

time_t Esp32Clock::now() {
    return time(nullptr);
}

LocalTime Esp32Clock::localNow() {
    struct tm timeinfo;
    LocalTime lt = {};
    if (getLocalTime(&timeinfo)) {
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
    configTime(0, 0, "pool.ntp.org");

    for (int retry = 0; retry < NTP_SYNC_RETRIES; retry++) {
        struct tm timeinfo;
        if (getLocalTime(&timeinfo)) {
            return;
        }
        if (retry < NTP_SYNC_RETRIES - 1) {
            int delayMs = NTP_BASE_DELAY_MS * (1 << retry);
            vTaskDelay(pdMS_TO_TICKS(delayMs));
        }
    }
}

void Esp32Clock::setTimezone(const std::string& tz) {
    setenv("TZ", tz.c_str(), 1);
    tzset();
}

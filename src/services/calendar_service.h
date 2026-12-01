// ABOUTME: Checks Google Calendar for bin collection events
// ABOUTME: Matches event titles against configured bin type patterns (today & upcoming)
#pragma once
#ifndef BINDICATOR_SRC_SERVICES_CALENDAR_SERVICE_H
#define BINDICATOR_SRC_SERVICES_CALENDAR_SERVICE_H

#include "src/platform/network.h"
#include "src/platform/clock.h"
#include "src/platform/log.h"
#include "src/services/auth_service.h"
#include "src/services/config_service.h"
#include "src/app/calendar_result.h"
#include <string>
#include <vector>
#include <utility>

namespace bindicator {

struct UpcomingBin {
    BinType binType;
    bool found = false;
    std::string date;     // Local date YYYY-MM-DD of next matching event
    std::string summary;  // Matching calendar event title
};

struct UpcomingResult {
    bool success = false;
    std::string today;               // Device local date YYYY-MM-DD
    std::vector<UpcomingBin> bins;   // One entry per configured BinType
};

class CalendarService {
public:
    static constexpr int DEFAULT_UPCOMING_DAYS = 42;  // 6 weeks

    CalendarService(Network& network, AuthService& auth,
                    ConfigService& config, Clock& clock, Log& log);

    CalendarResult checkToday();
    UpcomingResult checkUpcoming(int days = DEFAULT_UPCOMING_DAYS);
    std::vector<std::pair<std::string, std::string>> listCalendars();

private:
    Network& network_;
    AuthService& auth_;
    ConfigService& config_;
    Clock& clock_;
    Log& log_;

    std::string buildEventsUrl() const;
    std::string buildEventsRangeUrl(int days) const;
    std::string todayDateString() const;
    HttpResponse authorisedGet(const std::string& url);
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_SERVICES_CALENDAR_SERVICE_H

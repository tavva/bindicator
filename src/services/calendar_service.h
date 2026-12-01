// ABOUTME: Checks Google Calendar for bin collection events
// ABOUTME: Matches event titles against configured bin type patterns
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

class CalendarService {
public:
    CalendarService(Network& network, AuthService& auth,
                    ConfigService& config, Clock& clock, Log& log);

    CalendarResult checkToday();
    std::vector<std::pair<std::string, std::string>> listCalendars();

private:
    Network& network_;
    AuthService& auth_;
    ConfigService& config_;
    Clock& clock_;
    Log& log_;

    std::string buildEventsUrl() const;
    HttpResponse authorisedGet(const std::string& url);
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_SERVICES_CALENDAR_SERVICE_H

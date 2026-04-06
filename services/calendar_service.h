// ABOUTME: Checks Google Calendar for bin collection events
// ABOUTME: Matches event titles against configured bin type patterns
#pragma once

#include "platform/network.h"
#include "platform/clock.h"
#include "platform/log.h"
#include "services/auth_service.h"
#include "services/config_service.h"
#include "app/calendar_result.h"
#include <string>
#include <vector>
#include <utility>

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
};

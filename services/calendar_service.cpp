// ABOUTME: Queries Google Calendar API and matches events to configured bin types
// ABOUTME: Delegates auth to AuthService, date calculations to Clock
#include "calendar_service.h"
#include "json_utils.h"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <iomanip>

CalendarService::CalendarService(Network& network, AuthService& auth,
                                 ConfigService& config, Clock& clock, Log& log)
    : network_(network), auth_(auth), config_(config), clock_(clock), log_(log) {}

std::string CalendarService::buildEventsUrl() const {
    LocalTime today = clock_.localNow();

    std::ostringstream date;
    date << std::setfill('0')
         << today.year << "-"
         << std::setw(2) << today.month << "-"
         << std::setw(2) << today.day;

    std::string calendarId = config_.getCalendarId();
    return "https://www.googleapis.com/calendar/v3/calendars/" + calendarId +
           "/events?timeMin=" + date.str() + "T00:00:00Z" +
           "&timeMax=" + date.str() + "T23:59:59Z" +
           "&singleEvents=true";
}

static std::string toLower(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return result;
}

CalendarResult CalendarService::checkToday() {
    std::string token = auth_.getAccessToken();
    if (token.empty()) {
        return {false, {}};
    }

    std::string url = buildEventsUrl();
    Headers headers = {{"Authorization", "Bearer " + token}};
    HttpResponse resp = network_.get(url, headers);

    if (resp.statusCode != 200) {
        log_.error("calendar", "API request failed");
        return {false, {}};
    }

    std::vector<BinType> binTypes = config_.getBinTypes();
    std::vector<BinType> dueBins;

    // Walk through each item's summary and match against bin type patterns
    size_t pos = 0;
    while ((pos = resp.body.find("\"summary\"", pos)) != std::string::npos) {
        std::string summary = json::extractString(resp.body, "summary", pos);
        std::string lowerSummary = toLower(summary);
        pos += 1;

        for (const auto& bt : binTypes) {
            if (lowerSummary.find(toLower(bt.pattern)) != std::string::npos) {
                dueBins.push_back(bt);
            }
        }
    }

    return {true, dueBins};
}

std::vector<std::pair<std::string, std::string>> CalendarService::listCalendars() {
    std::string token = auth_.getAccessToken();
    if (token.empty()) {
        return {};
    }

    Headers headers = {{"Authorization", "Bearer " + token}};
    HttpResponse resp = network_.get(
        "https://www.googleapis.com/calendar/v3/users/me/calendarList", headers);

    if (resp.statusCode != 200) {
        return {};
    }

    std::vector<std::pair<std::string, std::string>> result;
    size_t pos = 0;
    while ((pos = resp.body.find("{", pos)) != std::string::npos) {
        std::string id = json::extractString(resp.body, "id", pos);
        std::string summary = json::extractString(resp.body, "summary", pos);

        size_t objEnd = resp.body.find("}", pos);
        if (objEnd == std::string::npos) break;
        pos = objEnd + 1;

        if (!id.empty()) {
            result.push_back({id, summary});
        }
    }

    return result;
}

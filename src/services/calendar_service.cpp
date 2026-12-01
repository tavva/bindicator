// ABOUTME: Queries Google Calendar API and matches events to configured bin types
// ABOUTME: Parses responses with ArduinoJson, handles 401 refresh, and deduplicates bins
#include "src/services/calendar_service.h"
#include "src/services/url_utils.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace bindicator {

CalendarService::CalendarService(Network& network, AuthService& auth,
                                 ConfigService& config, Clock& clock, Log& log)
    : network_(network), auth_(auth), config_(config), clock_(clock), log_(log) {}

static std::string formatUtcOffset(int offsetSeconds) {
    if (offsetSeconds == 0) return "Z";
    char sign = offsetSeconds >= 0 ? '+' : '-';
    int absSec = std::abs(offsetSeconds);
    int hours = absSec / 3600;
    int mins = (absSec % 3600) / 60;
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%c%02d:%02d", sign, hours, mins);
    return std::string(buf);
}

std::string CalendarService::buildEventsUrl() const {
    LocalTime today = clock_.localNow();

    char dateBuf[16];
    std::snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d",
                  today.year, today.month, today.day);
    std::string date(dateBuf);

    std::string offset = formatUtcOffset(clock_.utcOffsetSeconds());
    std::string encodedCalId = url_utils::encode(config_.getCalendarId());

    return "https://www.googleapis.com/calendar/v3/calendars/" + encodedCalId +
           "/events?timeMin=" + url_utils::encode(date + "T00:00:00" + offset) +
           "&timeMax=" + url_utils::encode(date + "T23:59:59" + offset) +
           "&singleEvents=true";
}

static std::string toLower(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

HttpResponse CalendarService::authorisedGet(const std::string& url) {
    std::string token = auth_.getAccessToken();
    if (token.empty()) {
        return {0, ""};
    }

    Headers headers = {{"Authorization", "Bearer " + token}};
    HttpResponse resp = network_.get(url, headers);

    if (resp.statusCode == 401) {
        log_.warn("calendar", "Received 401; refreshing access token and retrying");
        auth_.invalidateAccessToken();
        token = auth_.getAccessToken();
        if (token.empty()) {
            return {401, ""};
        }
        headers["Authorization"] = "Bearer " + token;
        resp = network_.get(url, headers);
    }

    return resp;
}

CalendarResult CalendarService::checkToday() {
    std::string url = buildEventsUrl();
    HttpResponse resp = authorisedGet(url);

    if (resp.statusCode != 200) {
        log_.error("calendar", "API request failed");
        return {false, {}};
    }

    JsonDocument doc;
    if (deserializeJson(doc, resp.body)) {
        log_.error("calendar", "Failed to parse events JSON");
        return {false, {}};
    }

    std::vector<BinType> binTypes = config_.getBinTypes();
    std::vector<BinType> dueBins;

    JsonArrayConst items = doc["items"].as<JsonArrayConst>();
    for (JsonVariantConst item : items) {
        if (!item.is<JsonObjectConst>()) continue;
        const char* status = item["status"] | "";
        if (std::string(status) == "cancelled") continue;

        const char* summaryRaw = item["summary"] | "";
        if (summaryRaw[0] == '\0') continue;

        std::string lowerSummary = toLower(summaryRaw);
        for (const auto& bt : binTypes) {
            if (bt.pattern.empty()) continue;
            if (lowerSummary.find(toLower(bt.pattern)) != std::string::npos) {
                bool alreadyAdded = std::any_of(
                    dueBins.begin(), dueBins.end(),
                    [&bt](const BinType& existing) { return existing.name == bt.name; });
                if (!alreadyAdded) {
                    dueBins.push_back(bt);
                }
            }
        }
    }

    return {true, dueBins};
}

std::vector<std::pair<std::string, std::string>> CalendarService::listCalendars() {
    HttpResponse resp = authorisedGet(
        "https://www.googleapis.com/calendar/v3/users/me/calendarList");

    if (resp.statusCode != 200) {
        return {};
    }

    JsonDocument doc;
    if (deserializeJson(doc, resp.body)) {
        log_.error("calendar", "Failed to parse calendarList JSON");
        return {};
    }

    std::vector<std::pair<std::string, std::string>> result;
    JsonArrayConst items = doc["items"].as<JsonArrayConst>();
    for (JsonVariantConst item : items) {
        if (!item.is<JsonObjectConst>()) continue;
        const char* id = item["id"] | "";
        const char* summary = item["summary"] | "";
        if (id[0] != '\0') {
            result.push_back({id, summary});
        }
    }

    return result;
}

}  // namespace bindicator

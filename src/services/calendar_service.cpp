// ABOUTME: Queries Google Calendar API and matches events to configured bin types
// ABOUTME: Parses responses with ArduinoJson, handles 401 refresh, and finds upcoming days
#include "src/services/calendar_service.h"
#include "src/services/url_utils.h"
#include "src/app/bindicator.h"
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

// Inverse of Howard Hinnant's civil-to-days algorithm
static void civilFromDays(int64_t z, int& year, int& month, int& day) {
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    uint64_t doe = static_cast<uint64_t>(z - era * 146097);
    uint64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = static_cast<int64_t>(yoe) + era * 400;
    uint64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    uint64_t mp = (5 * doy + 2) / 153;
    uint64_t d = doy - (153 * mp + 2) / 5 + 1;
    uint64_t m = mp + (mp < 10 ? 3 : -9);
    y += (m <= 2 ? 1 : 0);
    year = static_cast<int>(y);
    month = static_cast<int>(m);
    day = static_cast<int>(d);
}

static std::string formatDate(int year, int month, int day) {
    char dateBuf[16];
    std::snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d", year, month, day);
    return std::string(dateBuf);
}

std::string CalendarService::todayDateString() const {
    LocalTime today = clock_.localNow();
    return formatDate(today.year, today.month, today.day);
}

std::string CalendarService::buildEventsUrl() const {
    std::string date = todayDateString();
    std::string offset = formatUtcOffset(clock_.utcOffsetSeconds());
    std::string encodedCalId = url_utils::encode(config_.getCalendarId());

    return "https://www.googleapis.com/calendar/v3/calendars/" + encodedCalId +
           "/events?timeMin=" + url_utils::encode(date + "T00:00:00" + offset) +
           "&timeMax=" + url_utils::encode(date + "T23:59:59" + offset) +
           "&singleEvents=true";
}

std::string CalendarService::buildEventsRangeUrl(int days) const {
    LocalTime today = clock_.localNow();
    int clampedDays = days < 0 ? 0 : days;

    int64_t startOrdinal = Bindicator::daysFromCivil(today.year, today.month, today.day);
    int endYear = today.year, endMonth = today.month, endDay = today.day;
    civilFromDays(startOrdinal + clampedDays, endYear, endMonth, endDay);

    std::string startDate = formatDate(today.year, today.month, today.day);
    std::string endDate = formatDate(endYear, endMonth, endDay);
    std::string offset = formatUtcOffset(clock_.utcOffsetSeconds());
    std::string encodedCalId = url_utils::encode(config_.getCalendarId());

    return "https://www.googleapis.com/calendar/v3/calendars/" + encodedCalId +
           "/events?timeMin=" + url_utils::encode(startDate + "T00:00:00" + offset) +
           "&timeMax=" + url_utils::encode(endDate + "T23:59:59" + offset) +
           "&singleEvents=true&orderBy=startTime" +
           "&fields=" + url_utils::encode("items(status,summary,start)");
}

static std::string toLower(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

static std::string extractEventDate(JsonObjectConst item) {
    JsonObjectConst start = item["start"].as<JsonObjectConst>();
    if (start.isNull()) return "";
    const char* dateStr = start["date"] | "";
    if (dateStr[0] != '\0') {
        std::string s(dateStr);
        return s.size() >= 10 ? s.substr(0, 10) : s;
    }
    const char* dtStr = start["dateTime"] | "";
    if (dtStr[0] != '\0') {
        std::string s(dtStr);
        return s.size() >= 10 ? s.substr(0, 10) : s;
    }
    return "";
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

UpcomingResult CalendarService::checkUpcoming(int days) {
    UpcomingResult out;
    out.today = todayDateString();

    std::vector<BinType> binTypes = config_.getBinTypes();
    for (const auto& bt : binTypes) {
        UpcomingBin entry;
        entry.binType = bt;
        out.bins.push_back(std::move(entry));
    }

    std::string url = buildEventsRangeUrl(days);
    HttpResponse resp = authorisedGet(url);

    if (resp.statusCode != 200) {
        log_.error("calendar", "Upcoming events API request failed");
        return out;
    }

    JsonDocument doc;
    if (deserializeJson(doc, resp.body)) {
        log_.error("calendar", "Failed to parse upcoming events JSON");
        return out;
    }

    JsonArrayConst items = doc["items"].as<JsonArrayConst>();
    for (JsonVariantConst itemVar : items) {
        if (!itemVar.is<JsonObjectConst>()) continue;
        JsonObjectConst item = itemVar.as<JsonObjectConst>();

        const char* status = item["status"] | "";
        if (std::string(status) == "cancelled") continue;

        const char* summaryRaw = item["summary"] | "";
        if (summaryRaw[0] == '\0') continue;

        std::string eventDate = extractEventDate(item);
        if (eventDate.empty()) continue;

        // Multi-day event that began before today still applies today
        if (eventDate < out.today) {
            eventDate = out.today;
        }

        std::string lowerSummary = toLower(summaryRaw);
        for (auto& entry : out.bins) {
            if (entry.binType.pattern.empty()) continue;
            if (lowerSummary.find(toLower(entry.binType.pattern)) != std::string::npos) {
                if (!entry.found || eventDate < entry.date) {
                    entry.found = true;
                    entry.date = eventDate;
                    entry.summary = summaryRaw;
                }
            }
        }
    }

    std::stable_sort(out.bins.begin(), out.bins.end(),
                     [](const UpcomingBin& a, const UpcomingBin& b) {
                         if (a.found != b.found) return a.found;
                         if (!a.found) return false;
                         return a.date < b.date;
                     });

    out.success = true;
    return out;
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

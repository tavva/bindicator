// ABOUTME: Tests for CalendarService — calendar API queries and bin matching
// ABOUTME: Covers pretty-printed Google JSON, top-level summary immunity, dedup, 401 retry
#include <gtest/gtest.h>
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "src/services/calendar_service.h"
#include "src/services/auth_service.h"
#include "src/services/config_service.h"

using namespace bindicator;

class CalendarServiceTest : public ::testing::Test {
protected:
    FakeNetwork network;
    FakeStorage storage;
    FakeClock clock;
    FakeLog log;
    AuthService auth{network, storage, clock, log, "cid", "cs", "https://redir"};
    ConfigService config{storage, log};
    CalendarService calendar{network, auth, config, clock, log};

    void authorise() {
        storage.putString(AuthService::KEY_REFRESH_TOKEN, "rt");
        network.enqueuePost(200, R"json({"access_token": "at", "expires_in": 3600})json");
    }
};

TEST_F(CalendarServiceTest, ReturnsEmptyWhenNotAuthorised) {
    auto result = calendar.checkToday();
    EXPECT_FALSE(result.success);
}

TEST_F(CalendarServiceTest, MatchesPrettyPrintedGoogleEventsAndIgnoresCalendarSummary) {
    authorise();
    // Calendar's own top-level summary contains "(rubbish)" — must NOT trigger false positive
    network.enqueueGet(200, R"json({
      "kind": "calendar#events",
      "summary": "Home (rubbish) & Bins",
      "items": [
        {
          "kind": "calendar#event",
          "status": "confirmed",
          "summary": "Put out bins (recycling)"
        }
      ]
    })json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "recycling");
}

TEST_F(CalendarServiceTest, SkipsCancelledEventsAndDeduplicatesBins) {
    authorise();
    network.enqueueGet(200, R"json({
      "items": [
        { "status": "confirmed", "summary": "Morning (recycling)" },
        { "status": "confirmed", "summary": "Reminder (RECYCLING)" },
        { "status": "cancelled", "summary": "Cancelled (rubbish)" }
      ]
    })json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "recycling");
}

TEST_F(CalendarServiceTest, MatchesMultipleBins) {
    authorise();
    network.enqueueGet(200,
        R"json({"items": [{"summary": "(recycling)"}, {"summary": "(rubbish)"}]})json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 2u);
}

TEST_F(CalendarServiceTest, NoMatchReturnsEmptyList) {
    authorise();
    network.enqueueGet(200, R"json({"items": [{"summary": "Dentist appointment"}]})json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 0u);
}

TEST_F(CalendarServiceTest, EmptyCalendarReturnsEmptyList) {
    authorise();
    network.enqueueGet(200, R"json({"items": []})json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 0u);
}

TEST_F(CalendarServiceTest, ApiErrorReturnsFailure) {
    authorise();
    network.enqueueGet(500, "Internal Server Error");

    auto result = calendar.checkToday();
    EXPECT_FALSE(result.success);
}

TEST_F(CalendarServiceTest, RetriesOnceOn401AfterRefreshingToken) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "rt");
    storage.putString(AuthService::KEY_ACCESS_TOKEN, "stale_token");
    storage.putString(AuthService::KEY_TOKEN_EXPIRY, "999999");

    network.enqueueGet(401, R"json({"error": {"code": 401}})json");
    network.enqueuePost(200, R"json({"access_token": "fresh_token", "expires_in": 3600})json");
    network.enqueueGet(200, R"json({"items": [{"summary": "(rubbish)"}]})json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "rubbish");
}

TEST_F(CalendarServiceTest, EncodesCalendarIdAndIncludesUtcOffsetInEventsUrl) {
    authorise();
    config.setCalendarId("en.uk#holiday@group.v.calendar.google.com");
    clock.setLocalDate(2026, 7, 15, 10, 0);
    clock.offsetSeconds = 3600;  // BST (+01:00)
    network.enqueueGet(200, R"json({"items": []})json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_GE(network.requests.size(), 2u);
    const std::string& url = network.requests[1].url;
    EXPECT_NE(url.find("en.uk%23holiday%40group.v.calendar.google.com"), std::string::npos);
    EXPECT_NE(url.find("2026-07-15T00%3A00%3A00%2B01%3A00"), std::string::npos);
    EXPECT_NE(url.find("2026-07-15T23%3A59%3A59%2B01%3A00"), std::string::npos);
}

TEST_F(CalendarServiceTest, UsesConfiguredBinTypes) {
    authorise();
    config.setBinTypes({{"garden", "(garden waste)", Colour(0, 128, 0)}});
    network.enqueueGet(200, R"json({"items": [{"summary": "(garden waste)"}]})json");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "garden");
}

TEST_F(CalendarServiceTest, ListCalendarsHandlesNestedObjects) {
    authorise();
    network.enqueueGet(200, R"json({
      "kind": "calendar#calendarList",
      "items": [
        {
          "id": "cal1@gmail.com",
          "summary": "My Calendar",
          "defaultReminders": [
            { "method": "popup", "minutes": 30 }
          ],
          "notificationSettings": {
            "notifications": [{ "type": "eventCreation", "method": "email" }]
          }
        },
        {
          "id": "cal2@group.calendar.google.com",
          "summary": "Bins"
        }
      ]
    })json");

    auto result = calendar.listCalendars();
    ASSERT_EQ(result.size(), 2u);
    EXPECT_EQ(result[0].first, "cal1@gmail.com");
    EXPECT_EQ(result[0].second, "My Calendar");
    EXPECT_EQ(result[1].first, "cal2@group.calendar.google.com");
    EXPECT_EQ(result[1].second, "Bins");
}

TEST_F(CalendarServiceTest, CheckUpcomingQueriesSixWeekWindowAndFindsEarliestPerBin) {
    authorise();
    clock.setLocalDate(2026, 12, 1, 10, 0);  // +42 days = 2027-01-12 (crosses year boundary!)
    config.setBinTypes({
        {"recycling", "(recycling)", Colour(0, 255, 0)},
        {"rubbish", "(rubbish)", Colour(255, 0, 0)},
        {"garden", "(garden)", Colour(0, 128, 0)},
    });

    network.enqueueGet(200, R"json({
      "items": [
        { "status": "cancelled", "summary": "Cancelled (recycling)", "start": { "date": "2026-12-02" } },
        { "status": "confirmed", "summary": "Later (recycling)", "start": { "date": "2026-12-17" } },
        { "status": "confirmed", "summary": "Bins (recycling)", "start": { "date": "2026-12-03" } },
        { "status": "confirmed", "summary": "Bins (rubbish)", "start": { "dateTime": "2026-12-10T07:00:00Z" } }
      ]
    })json");

    auto res = calendar.checkUpcoming(42);
    ASSERT_TRUE(res.success);
    EXPECT_EQ(res.today, "2026-12-01");
    ASSERT_EQ(res.bins.size(), 3u);

    // recycling -> earliest non-cancelled match (2026-12-03, not 12-17 or cancelled 12-02)
    EXPECT_EQ(res.bins[0].binType.name, "recycling");
    EXPECT_TRUE(res.bins[0].found);
    EXPECT_EQ(res.bins[0].date, "2026-12-03");
    EXPECT_EQ(res.bins[0].summary, "Bins (recycling)");

    // rubbish -> timed event dateTime parsed to YYYY-MM-DD
    EXPECT_EQ(res.bins[1].binType.name, "rubbish");
    EXPECT_TRUE(res.bins[1].found);
    EXPECT_EQ(res.bins[1].date, "2026-12-10");

    // garden -> not found in next 6 weeks
    EXPECT_EQ(res.bins[2].binType.name, "garden");
    EXPECT_FALSE(res.bins[2].found);
    EXPECT_TRUE(res.bins[2].date.empty());

    // Verify 6-week window (2026-12-01 -> 2027-01-12), orderBy, and fields filter
    ASSERT_GE(network.requests.size(), 2u);
    const std::string& url = network.requests[1].url;
    EXPECT_NE(url.find("2026-12-01T00%3A00%3A00Z"), std::string::npos);
    EXPECT_NE(url.find("2027-01-12T23%3A59%3A59Z"), std::string::npos);
    EXPECT_NE(url.find("orderBy=startTime"), std::string::npos);
    EXPECT_NE(url.find("fields="), std::string::npos);
}

TEST_F(CalendarServiceTest, CheckUpcomingSortsChronologicallyWithNotFoundLast) {
    authorise();
    clock.setLocalDate(2026, 12, 22, 20, 0);
    config.setBinTypes({
        {"recycling", "(recycling)", Colour(0, 180, 255)},
        {"garden", "(garden)", Colour(0, 128, 0)},
        {"rubbish", "(rubbish)", Colour(0, 255, 0)},
        {"food", "(food)", Colour(255, 200, 0)},
    });

    network.enqueueGet(200, R"json({
      "items": [
        { "status": "confirmed", "summary": "Bins (rubbish)", "start": { "date": "2026-12-28" } },
        { "status": "confirmed", "summary": "Bins (food)", "start": { "date": "2026-12-28" } },
        { "status": "confirmed", "summary": "Bins (recycling)", "start": { "date": "2026-12-31" } }
      ]
    })json");

    auto res = calendar.checkUpcoming(42);
    ASSERT_TRUE(res.success);
    ASSERT_EQ(res.bins.size(), 4u);

    // Earliest date first; same-day tie preserves configured order (rubbish before food)
    EXPECT_EQ(res.bins[0].binType.name, "rubbish");
    EXPECT_EQ(res.bins[0].date, "2026-12-28");
    EXPECT_EQ(res.bins[1].binType.name, "food");
    EXPECT_EQ(res.bins[1].date, "2026-12-28");
    EXPECT_EQ(res.bins[2].binType.name, "recycling");
    EXPECT_EQ(res.bins[2].date, "2026-12-31");
    // Not found goes last
    EXPECT_EQ(res.bins[3].binType.name, "garden");
    EXPECT_FALSE(res.bins[3].found);
}


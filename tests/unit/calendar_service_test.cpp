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

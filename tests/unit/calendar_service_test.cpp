// ABOUTME: Tests for CalendarService — calendar API queries and bin matching
// ABOUTME: Covers checkToday pattern matching, multiple bins, errors, listCalendars
#include <gtest/gtest.h>
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "services/calendar_service.h"
#include "services/auth_service.h"
#include "services/config_service.h"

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
        storage.putString("oauth_refresh_token", "rt");
        network.enqueuePost(200, R"({"access_token":"at","expires_in":3600})");
    }
};

TEST_F(CalendarServiceTest, ReturnsEmptyWhenNotAuthorised) {
    auto result = calendar.checkToday();
    EXPECT_FALSE(result.success);
}

TEST_F(CalendarServiceTest, MatchesRecyclingEvent) {
    authorise();
    network.enqueueGet(200, R"j({"items":[{"summary":"Put out bins (recycling)"}]})j");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "recycling");
}

TEST_F(CalendarServiceTest, MatchesRubbishEvent) {
    authorise();
    network.enqueueGet(200, R"j({"items":[{"summary":"Bins (rubbish)"}]})j");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "rubbish");
}

TEST_F(CalendarServiceTest, MatchesMultipleBins) {
    authorise();
    network.enqueueGet(200,
        R"j({"items":[{"summary":"(recycling)"},{"summary":"(rubbish)"}]})j");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 2u);
}

TEST_F(CalendarServiceTest, NoMatchReturnsEmptyList) {
    authorise();
    network.enqueueGet(200, R"({"items":[{"summary":"Dentist appointment"}]})");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.dueBins.size(), 0u);
}

TEST_F(CalendarServiceTest, EmptyCalendarReturnsEmptyList) {
    authorise();
    network.enqueueGet(200, R"({"items":[]})");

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

TEST_F(CalendarServiceTest, UsesConfiguredBinTypes) {
    authorise();
    config.setBinTypes({{"garden", "(garden waste)", Colour(0, 128, 0)}});
    network.enqueueGet(200, R"j({"items":[{"summary":"(garden waste)"}]})j");

    auto result = calendar.checkToday();
    ASSERT_TRUE(result.success);
    ASSERT_EQ(result.dueBins.size(), 1u);
    EXPECT_EQ(result.dueBins[0].name, "garden");
}

TEST_F(CalendarServiceTest, ListCalendarsReturnsCalendars) {
    authorise();
    network.enqueueGet(200,
        R"({"items":[{"id":"cal1","summary":"My Calendar"},{"id":"cal2","summary":"Bins"}]})");

    auto result = calendar.listCalendars();
    ASSERT_EQ(result.size(), 2u);
    EXPECT_EQ(result[0].first, "cal1");
    EXPECT_EQ(result[0].second, "My Calendar");
    EXPECT_EQ(result[1].first, "cal2");
    EXPECT_EQ(result[1].second, "Bins");
}

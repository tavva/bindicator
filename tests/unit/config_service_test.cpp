// ABOUTME: Tests for ConfigService — typed access to persistent configuration
// ABOUTME: Covers defaults, NVS key limits, safe parsing, bin serialisation, isConfigured
#include <gtest/gtest.h>
#include <cstring>
#include "fakes/fake_storage.h"
#include "fakes/fake_log.h"
#include "src/services/config_service.h"

using namespace bindicator;

class ConfigServiceTest : public ::testing::Test {
protected:
    FakeStorage storage;
    FakeLog log;
    ConfigService config{storage, log};
};

TEST_F(ConfigServiceTest, AllNvsKeysFitWithin15Chars) {
    EXPECT_LE(std::strlen(ConfigService::KEY_WIFI_SSID), 15u);
    EXPECT_LE(std::strlen(ConfigService::KEY_WIFI_PASSWORD), 15u);
    EXPECT_LE(std::strlen(ConfigService::KEY_CALENDAR_ID), 15u);
    EXPECT_LE(std::strlen(ConfigService::KEY_RESET_HOUR), 15u);
    EXPECT_LE(std::strlen(ConfigService::KEY_TIMEZONE), 15u);
    EXPECT_LE(std::strlen(ConfigService::KEY_BIN_TYPES), 15u);
    EXPECT_LE(std::strlen(ConfigService::KEY_OAUTH_REFRESH_TOKEN), 15u);
}

TEST_F(ConfigServiceTest, DefaultWifiCredentials) {
    EXPECT_EQ(config.getWifiSSID(), "");
    EXPECT_EQ(config.getWifiPassword(), "");
}

TEST_F(ConfigServiceTest, SetAndGetWifiCredentials) {
    config.setWifiSSID("MyNetwork");
    config.setWifiPassword("secret123");
    EXPECT_EQ(config.getWifiSSID(), "MyNetwork");
    EXPECT_EQ(config.getWifiPassword(), "secret123");
}

TEST_F(ConfigServiceTest, DefaultCalendarId) {
    EXPECT_EQ(config.getCalendarId(), "primary");
}

TEST_F(ConfigServiceTest, SetAndGetCalendarId) {
    config.setCalendarId("abc@group.calendar.google.com");
    EXPECT_EQ(config.getCalendarId(), "abc@group.calendar.google.com");
}

TEST_F(ConfigServiceTest, DefaultResetHour) {
    EXPECT_EQ(config.getResetHour(), 3);
}

TEST_F(ConfigServiceTest, SetAndGetResetHourClampsRange) {
    config.setResetHour(5);
    EXPECT_EQ(config.getResetHour(), 5);
    config.setResetHour(-4);
    EXPECT_EQ(config.getResetHour(), 0);
    config.setResetHour(99);
    EXPECT_EQ(config.getResetHour(), 23);
}

TEST_F(ConfigServiceTest, CorruptResetHourFallsBackToDefault) {
    storage.putString(ConfigService::KEY_RESET_HOUR, "not-a-number");
    EXPECT_EQ(config.getResetHour(), 3);
}

TEST_F(ConfigServiceTest, DefaultTimezone) {
    EXPECT_EQ(config.getTimezone(), "Europe/London");
}

TEST_F(ConfigServiceTest, SetAndGetTimezone) {
    config.setTimezone("America/New_York");
    EXPECT_EQ(config.getTimezone(), "America/New_York");
}

TEST_F(ConfigServiceTest, DefaultBinTypes) {
    auto types = config.getBinTypes();
    ASSERT_EQ(types.size(), 2u);
    EXPECT_EQ(types[0].name, "recycling");
    EXPECT_EQ(types[0].pattern, "(recycling)");
    EXPECT_EQ(types[0].colour, Colour(0, 255, 0));
    EXPECT_EQ(types[1].name, "rubbish");
    EXPECT_EQ(types[1].pattern, "(rubbish)");
    EXPECT_EQ(types[1].colour, Colour(255, 0, 0));
}

TEST_F(ConfigServiceTest, SetAndGetBinTypesWithEscapedCharacters) {
    std::vector<BinType> custom = {
        {"garden \"green\"", "(garden waste)", Colour(0, 128, 0)},
    };
    config.setBinTypes(custom);
    auto result = config.getBinTypes();
    ASSERT_EQ(result.size(), 1u);
    EXPECT_EQ(result[0].name, "garden \"green\"");
    EXPECT_EQ(result[0].pattern, "(garden waste)");
    EXPECT_EQ(result[0].colour, Colour(0, 128, 0));
}

TEST_F(ConfigServiceTest, CorruptBinTypesFallsBackToDefaults) {
    storage.putString(ConfigService::KEY_BIN_TYPES, "{broken json");
    auto result = config.getBinTypes();
    ASSERT_EQ(result.size(), 2u);
    EXPECT_EQ(result[0].name, "recycling");
}

TEST_F(ConfigServiceTest, IsConfiguredRequiresAll) {
    EXPECT_FALSE(config.isConfigured());

    config.setWifiSSID("net");
    config.setWifiPassword("pass");
    EXPECT_FALSE(config.isConfigured());  // still missing oauth

    storage.putString(ConfigService::KEY_OAUTH_REFRESH_TOKEN, "tok");
    EXPECT_TRUE(config.isConfigured());
}

TEST_F(ConfigServiceTest, PersistsToStorage) {
    config.setWifiSSID("net");
    ConfigService config2(storage, log);
    EXPECT_EQ(config2.getWifiSSID(), "net");
}

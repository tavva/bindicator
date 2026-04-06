// ABOUTME: Tests for ConfigService — typed access to persistent configuration
// ABOUTME: Covers defaults, getters/setters, bin type serialisation, isConfigured
#include <gtest/gtest.h>
#include "fakes/fake_storage.h"
#include "fakes/fake_log.h"
#include "services/config_service.h"

class ConfigServiceTest : public ::testing::Test {
protected:
    FakeStorage storage;
    FakeLog log;
    ConfigService config{storage, log};
};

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

TEST_F(ConfigServiceTest, SetAndGetResetHour) {
    config.setResetHour(5);
    EXPECT_EQ(config.getResetHour(), 5);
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

TEST_F(ConfigServiceTest, SetAndGetBinTypes) {
    std::vector<BinType> custom = {
        {"garden", "(garden)", Colour(0, 128, 0)},
    };
    config.setBinTypes(custom);
    auto result = config.getBinTypes();
    ASSERT_EQ(result.size(), 1u);
    EXPECT_EQ(result[0].name, "garden");
    EXPECT_EQ(result[0].pattern, "(garden)");
    EXPECT_EQ(result[0].colour, Colour(0, 128, 0));
}

TEST_F(ConfigServiceTest, IsConfiguredRequiresAll) {
    EXPECT_FALSE(config.isConfigured());

    config.setWifiSSID("net");
    config.setWifiPassword("pass");
    EXPECT_FALSE(config.isConfigured());  // still missing oauth

    storage.putString("oauth_refresh_token", "tok");
    EXPECT_TRUE(config.isConfigured());  // wifi + oauth + calendar_id has default
}

TEST_F(ConfigServiceTest, PersistsToStorage) {
    config.setWifiSSID("net");
    // Create a new ConfigService reading from the same storage
    ConfigService config2(storage, log);
    EXPECT_EQ(config2.getWifiSSID(), "net");
}

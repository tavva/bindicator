// ABOUTME: Integration tests for the App container
// ABOUTME: Tests boot recovery, periodic polling, backoff retries, button input, web callbacks
#include <gtest/gtest.h>
#include "fakes/fake_display.h"
#include "fakes/fake_network.h"
#include "fakes/fake_http_server.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_input.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_task_runner.h"
#include "fakes/fake_log.h"
#include "fakes/fake_mailbox.h"
#include "src/app/calendar_result.h"
#include "src/app/app.h"

using namespace bindicator;

class AppTest : public ::testing::Test {
protected:
    FakeDisplay display;
    FakeNetwork network;
    FakeHttpServer httpServer;
    FakeStorage storage;
    FakeInput input;
    FakeClock clock;
    FakeTaskRunner taskRunner;
    FakeLog log;
    Mailbox<CalendarResult> calendarMailbox{4};

    App createApp() {
        return App(display, network, httpServer, storage, input, clock,
                   taskRunner, log, calendarMailbox,
                   {"test-cid", "test-secret", "https://redir.example"});
    }

    void configureFullSetup() {
        storage.putString(ConfigService::KEY_WIFI_SSID, "TestNetwork");
        storage.putString(ConfigService::KEY_WIFI_PASSWORD, "TestPass");
        storage.putString(ConfigService::KEY_OAUTH_REFRESH_TOKEN, "fake-refresh-token");
        storage.putString(ConfigService::KEY_CALENDAR_ID, "test@group.calendar.google.com");
        storage.putString(ConfigService::KEY_TIMEZONE, "Europe/London");
    }

    void enqueueTokenRefresh() {
        network.enqueuePost(200,
            R"({"access_token": "fake-access", "expires_in": 3600})");
    }

    void enqueueCalendarResponse(const std::string& body) {
        network.enqueueGet(200, body);
    }

    std::string calendarResponseWithBins(const std::vector<std::string>& summaries) {
        std::string body = R"({"items": [)";
        for (size_t i = 0; i < summaries.size(); i++) {
            if (i > 0) body += ",";
            body += R"({"summary": ")" + summaries[i] + R"("})";
        }
        body += "]}";
        return body;
    }
};

TEST_F(AppTest, BootWithNoConfigEntersSetupAndStartsAP) {
    auto app = createApp();
    app.setup();

    EXPECT_TRUE(network.apActive);
    EXPECT_EQ(network.apName, "Bindicator Setup");
    EXPECT_TRUE(httpServer.started);
    EXPECT_EQ(app.getState(), BindicatorState::SETUP);
}

TEST_F(AppTest, BootWithValidConfigConnectsAndSyncsTime) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    EXPECT_TRUE(network.connected);
    EXPECT_EQ(clock.syncCount, 1);
    EXPECT_EQ(network.mdnsHostname, "bindicator");
    EXPECT_TRUE(httpServer.started);
    EXPECT_FALSE(network.apActive);
}

TEST_F(AppTest, BootWithValidConfigButWifiFailsEntersErrorWifiAndRetries) {
    configureFullSetup();
    network.connectShouldSucceed = false;

    auto app = createApp();
    app.setup();

    EXPECT_EQ(app.getState(), BindicatorState::ERROR_WIFI);
    EXPECT_TRUE(network.apActive);
    EXPECT_TRUE(taskRunner.tasks.empty());  // no calendar check without WiFi

    // Advance past initial retry delay (30s) with WiFi now working
    network.connectShouldSucceed = true;
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));
    clock.advanceMs(31000);
    app.loop();

    EXPECT_TRUE(network.connected);
    EXPECT_FALSE(network.apActive);
    EXPECT_EQ(app.getState(), BindicatorState::LOADING);
    EXPECT_FALSE(taskRunner.tasks.empty());

    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
}

TEST_F(AppTest, TimezoneAppliedFromConfigOnBoot) {
    configureFullSetup();
    storage.putString(ConfigService::KEY_TIMEZONE, "America/New_York");
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    EXPECT_EQ(clock.tz, "America/New_York");
}

TEST_F(AppTest, CalendarCheckFindsBinsEntersBinDue) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({"Collection (recycling)"}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();

    EXPECT_EQ(app.getState(), BindicatorState::BIN_DUE);
    ASSERT_EQ(app.getDueBins().size(), 1u);
    EXPECT_EQ(app.getDueBins()[0].name, "recycling");
}

TEST_F(AppTest, CalendarCheckNoBinsEntersIdle) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();

    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
}

TEST_F(AppTest, ShortPressTogglesBinDueAndCompleted) {
    configureFullSetup();
    clock.setLocalDate(2026, 4, 5, 19, 0);
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({"Collection (rubbish)"}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::BIN_DUE);

    // Mark done at 19:00 -> stays COMPLETED (does not immediately reset!)
    input.push(InputEvent::SHORT_PRESS);
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::COMPLETED);

    // Another tick at 19:00 still stays COMPLETED
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::COMPLETED);

    // Short press again -> undoes back to BIN_DUE
    input.push(InputEvent::SHORT_PRESS);
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::BIN_DUE);
}

TEST_F(AppTest, LongPressEntersAndExitsSetupMode) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
    EXPECT_FALSE(network.apActive);

    // Long press enters SETUP with AP active
    input.push(InputEvent::LONG_PRESS);
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::SETUP);
    EXPECT_TRUE(network.apActive);

    // Long press again while configured + connected exits SETUP
    enqueueCalendarResponse(calendarResponseWithBins({}));
    input.push(InputEvent::LONG_PRESS);
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::LOADING);
    EXPECT_FALSE(network.apActive);
}

TEST_F(AppTest, ResetHourNextMorningTriggersRecheck) {
    configureFullSetup();
    clock.setLocalDate(2026, 4, 5, 19, 0);
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({"Collection (recycling)"}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // -> BIN_DUE

    input.push(InputEvent::SHORT_PRESS);
    app.loop();  // -> COMPLETED
    EXPECT_EQ(app.getState(), BindicatorState::COMPLETED);

    // Advance to next morning 03:00
    clock.setLocalDate(2026, 4, 6, 3, 0);
    enqueueCalendarResponse(calendarResponseWithBins({}));

    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::LOADING);

    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
}

TEST_F(AppTest, RebootRestoresCompletedStateBeforeResetHour) {
    configureFullSetup();
    clock.setLocalDate(2026, 4, 5, 19, 0);
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({"Collection (recycling)"}));

    {
        auto app = createApp();
        app.setup();
        taskRunner.runAllTasks();
        app.loop();
        input.push(InputEvent::SHORT_PRESS);
        app.loop();
        ASSERT_EQ(app.getState(), BindicatorState::COMPLETED);
    }

    // Reboot same evening at 20:00 -> must restore COMPLETED and NOT overwrite via calendar
    clock.setLocalDate(2026, 4, 5, 20, 0);
    auto app2 = createApp();
    app2.setup();
    EXPECT_EQ(app2.getState(), BindicatorState::COMPLETED);
    EXPECT_TRUE(taskRunner.tasks.empty());
}

TEST_F(AppTest, PeriodicPollingChecksCalendarAgainAfterInterval) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
    EXPECT_TRUE(taskRunner.tasks.empty());

    // Advance 15 minutes -> triggers periodic poll and finds new bin
    enqueueCalendarResponse(calendarResponseWithBins({"Evening (rubbish)"}));
    clock.advanceMs(App::CALENDAR_POLL_INTERVAL_MS);
    app.loop();
    ASSERT_FALSE(taskRunner.tasks.empty());

    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::BIN_DUE);
}

TEST_F(AppTest, ApiErrorRetriesAfterBackoffAndRecovers) {
    configureFullSetup();
    enqueueTokenRefresh();
    network.enqueueGet(500, "Server error");

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::ERROR_API);

    // Before backoff elapses, no retry
    clock.advanceMs(10000);
    app.loop();
    EXPECT_TRUE(taskRunner.tasks.empty());

    // After 30s backoff elapses, retries and recovers
    enqueueCalendarResponse(calendarResponseWithBins({}));
    clock.advanceMs(25000);
    app.loop();
    ASSERT_FALSE(taskRunner.tasks.empty());

    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
}

TEST_F(AppTest, WifiDisconnectAndRecoveryTriggersCalendarRecheck) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // -> IDLE

    // Disconnect
    network.connected = false;
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::ERROR_WIFI);
    EXPECT_TRUE(network.apActive);
    EXPECT_TRUE(network.mdnsHostname.empty());

    // Reconnect
    network.connected = true;
    enqueueCalendarResponse(calendarResponseWithBins({"(recycling)"}));
    app.loop();

    EXPECT_FALSE(network.apActive);
    EXPECT_EQ(network.mdnsHostname, "bindicator");
    EXPECT_EQ(app.getState(), BindicatorState::LOADING);
    ASSERT_FALSE(taskRunner.tasks.empty());

    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::BIN_DUE);
}

TEST_F(AppTest, CompletingOAuthInSetupExitsSetupAndChecksCalendar) {
    storage.putString(ConfigService::KEY_WIFI_SSID, "TestNetwork");
    storage.putString(ConfigService::KEY_WIFI_PASSWORD, "TestPass");

    auto app = createApp();
    app.setup();
    EXPECT_EQ(app.getState(), BindicatorState::SETUP);
    EXPECT_TRUE(network.apActive);
    EXPECT_TRUE(network.connected);

    // Complete OAuth callback via WebServer
    network.enqueuePost(200,
        R"({"access_token": "at", "refresh_token": "rt", "expires_in": 3600})");
    auto resp = httpServer.simulateRequest("/oauth_callback?code=abc", "GET");
    EXPECT_EQ(resp.statusCode, 200);

    enqueueCalendarResponse(calendarResponseWithBins({}));
    app.loop();

    EXPECT_FALSE(network.apActive);
    EXPECT_EQ(app.getState(), BindicatorState::LOADING);
    ASSERT_FALSE(taskRunner.tasks.empty());

    taskRunner.runAllTasks();
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
}

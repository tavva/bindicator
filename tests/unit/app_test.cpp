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
#include "fakes/fake_firmware_updater.h"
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
    FakeFirmwareUpdater firmwareUpdater;
    Mailbox<CalendarResult> calendarMailbox{4};

    App createApp() {
        return App(display, network, httpServer, storage, input, clock,
                   taskRunner, log, calendarMailbox, firmwareUpdater,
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

TEST_F(AppTest, OtaUploadSucceedsAndRebootsAfterDelay) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // -> IDLE

    auto resp = httpServer.simulateUpload(
        "/api/ota", "bindicator.ino.bin", {"abcd", "efgh"}, 8);
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(firmwareUpdater.rebootCount, 0);

    // Before reboot delay, reboot is not triggered and calendar polling stays paused
    clock.advanceMs(App::OTA_REBOOT_DELAY_MS - 100);
    app.loop();
    EXPECT_EQ(firmwareUpdater.rebootCount, 0);
    EXPECT_TRUE(taskRunner.tasks.empty());

    // After reboot delay, reboot is triggered once
    clock.advanceMs(150);
    app.loop();
    EXPECT_EQ(firmwareUpdater.rebootCount, 1);
}

TEST_F(AppTest, OtaUploadRejectedWhileCalendarCheckInFlight) {
    configureFullSetup();
    auto app = createApp();
    app.setup();  // Spawns initial calendar task (not yet run -> in flight)

    auto resp = httpServer.simulateUpload("/api/ota", "fw.bin", {"abcd"}, 4);
    EXPECT_EQ(resp.statusCode, 503);
    EXPECT_EQ(firmwareUpdater.beginCount, 0);
    EXPECT_EQ(firmwareUpdater.rebootCount, 0);
}

TEST_F(AppTest, OtaUploadFailureDoesNotRebootAndResumesOperation) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // -> IDLE

    firmwareUpdater.failOnWrite = true;
    auto resp = httpServer.simulateUpload("/api/ota", "fw.bin", {"bad"}, 3);
    EXPECT_EQ(resp.statusCode, 500);
    EXPECT_EQ(firmwareUpdater.rebootCount, 0);

    // Advance past error display timeout and periodic poll interval
    clock.advanceMs(App::OTA_ERROR_DISPLAY_MS + 100);
    app.loop();
    EXPECT_EQ(firmwareUpdater.rebootCount, 0);

    clock.advanceMs(App::CALENDAR_POLL_INTERVAL_MS);
    app.loop();
    EXPECT_FALSE(taskRunner.tasks.empty());  // Periodic polling resumed
}

TEST_F(AppTest, DeferredRollbackConfirmsAfterSustainedHealthyWifi) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();

    // First healthy loop starts the validation timer
    app.loop();
    EXPECT_EQ(firmwareUpdater.markValidCount, 0);

    // Still before 10s threshold
    clock.advanceMs(App::ROLLBACK_CONFIRM_DELAY_MS - 500);
    app.loop();
    EXPECT_EQ(firmwareUpdater.markValidCount, 0);

    // Past 10s threshold -> confirmed exactly once
    clock.advanceMs(600);
    app.loop();
    EXPECT_EQ(firmwareUpdater.markValidCount, 1);

    clock.advanceMs(App::ROLLBACK_CONFIRM_DELAY_MS);
    app.loop();
    EXPECT_EQ(firmwareUpdater.markValidCount, 1);
}

TEST_F(AppTest, DeferredRollbackDoesNotConfirmWhileInWifiError) {
    configureFullSetup();
    network.connectShouldSucceed = false;

    auto app = createApp();
    app.setup();
    EXPECT_EQ(app.getState(), BindicatorState::ERROR_WIFI);

    app.loop();
    clock.advanceMs(App::ROLLBACK_CONFIRM_DELAY_MS + 5000);
    app.loop();
    EXPECT_EQ(firmwareUpdater.markValidCount, 0);
}

TEST_F(AppTest, DeferredRollbackConfirmsUnconfiguredSetupModeWhenApIsUp) {
    auto app = createApp();
    app.setup();
    EXPECT_EQ(app.getState(), BindicatorState::SETUP);
    EXPECT_TRUE(network.apActive);

    app.loop();
    EXPECT_EQ(firmwareUpdater.markValidCount, 0);

    clock.advanceMs(App::ROLLBACK_CONFIRM_DELAY_MS + 100);
    app.loop();
    EXPECT_EQ(firmwareUpdater.markValidCount, 1);
}

TEST_F(AppTest, ShortPressInIdleTriggersWinkingSmileyAndStaysIdle) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();
    ASSERT_EQ(app.getState(), BindicatorState::IDLE);

    // Screen is blank in IDLE
    EXPECT_EQ(display.pixels[1][1].r, 0u);

    // Short press triggers smiley face without leaving IDLE
    input.push(InputEvent::SHORT_PRESS);
    app.loop();
    EXPECT_EQ(app.getState(), BindicatorState::IDLE);
    EXPECT_GT(display.pixels[1][1].r, 0u);
    EXPECT_GT(display.pixels[1][5].r, 0u);

    // Winks right eye (top of right eye closes, bottom bar stays lit)
    clock.advanceMs(950);
    app.loop();
    EXPECT_GT(display.pixels[1][1].r, 0u);
    EXPECT_EQ(display.pixels[1][5].r, 0u);
    EXPECT_GT(display.pixels[2][5].r, 0u);

    // Returns blank after animation ends
    clock.advanceMs(1500);
    app.loop();
    EXPECT_EQ(display.pixels[1][1].r, 0u);
    EXPECT_EQ(display.pixels[2][5].r, 0u);
}

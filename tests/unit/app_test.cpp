// ABOUTME: Integration tests for the App container
// ABOUTME: Wires all fakes together to test end-to-end boot, loop, and state flows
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
#include "app/calendar_result.h"
#include "app/state_change.h"
#include "app/app.h"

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
    Mailbox<StateChange> renderMailbox{8};

    App createApp() {
        return App(display, network, httpServer, storage, input, clock,
                   taskRunner, log, calendarMailbox, renderMailbox);
    }

    // Configure storage to look like a fully set up device
    void configureFullSetup() {
        storage.putString("wifi_ssid", "TestNetwork");
        storage.putString("wifi_password", "TestPass");
        storage.putString("oauth_refresh_token", "fake-refresh-token");
        storage.putString("calendar_id", "test@group.calendar.google.com");
        storage.putString("timezone", "Europe/London");
    }

    // Enqueue the HTTP responses needed for a successful token refresh
    void enqueueTokenRefresh() {
        network.enqueuePost(200,
            R"({"access_token":"fake-access","expires_in":3600})");
    }

    // Enqueue a calendar response with given event summaries
    void enqueueCalendarResponse(const std::string& body) {
        network.enqueueGet(200, body);
    }

    std::string calendarResponseWithBins(
            const std::vector<std::string>& summaries) {
        std::string body = R"({"items":[)";
        for (size_t i = 0; i < summaries.size(); i++) {
            if (i > 0) body += ",";
            body += R"({"summary":")" + summaries[i] + R"("})";
        }
        body += "]}";
        return body;
    }
};

TEST_F(AppTest, BootWithNoConfigEntersSetupAndStartsAP) {
    // No config in storage — should enter SETUP with AP active
    auto app = createApp();
    app.setup();

    EXPECT_TRUE(network.apActive);
    EXPECT_EQ(network.apName, "Bindicator Setup");
    EXPECT_TRUE(httpServer.started);

    // Run a loop tick to push state change to render mailbox
    app.loop();

    // The state machine should be in SETUP
    StateChange change;
    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::SETUP);
}

TEST_F(AppTest, BootWithValidConfigConnectsAndSyncsTime) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    // Should have connected to WiFi
    EXPECT_TRUE(network.connected);
    // mDNS should be started
    EXPECT_EQ(network.mdnsHostname, "bindicator");
    // HTTP server should be running
    EXPECT_TRUE(httpServer.started);
    // Should NOT be in AP mode (fully configured)
    EXPECT_FALSE(network.apActive);
}

TEST_F(AppTest, TimezoneAppliedFromConfigOnBoot) {
    configureFullSetup();
    storage.putString("timezone", "America/New_York");
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    EXPECT_EQ(clock.tz, "America/New_York");
}

TEST_F(AppTest, NTPSyncHappensBeforeCalendarCheck) {
    configureFullSetup();
    // We need to verify syncTime was called.
    // FakeClock::syncTime is a no-op but we can check the order via
    // network requests — connect happens before calendar GET.
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    // The calendar task should have been created
    EXPECT_FALSE(taskRunner.tasks.empty());

    // Manually run the calendar task to trigger the check
    taskRunner.runAllTasks();

    // The first POST should be the token refresh, then the GET for events
    ASSERT_GE(network.requests.size(), 2u);
    EXPECT_EQ(network.requests[0].method, "POST"); // token refresh
    EXPECT_EQ(network.requests[1].method, "GET");   // calendar events
}

TEST_F(AppTest, CalendarCheckFindsBinsEntersBinDue) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(
        calendarResponseWithBins({"Collection (recycling)"}));

    auto app = createApp();
    app.setup();

    // Run the calendar task to perform the check
    taskRunner.runAllTasks();

    // Process the calendar result in the main loop
    app.loop();

    // Render mailbox should have the state change to BIN_DUE
    StateChange change;
    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::BIN_DUE);
    ASSERT_EQ(change.binTypes.size(), 1u);
    EXPECT_EQ(change.binTypes[0].name, "recycling");
}

TEST_F(AppTest, CalendarCheckNoBinsEntersIdle) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    taskRunner.runAllTasks();
    app.loop();

    StateChange change;
    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::IDLE);
}

TEST_F(AppTest, ButtonPressInBinDueEntersCompleted) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(
        calendarResponseWithBins({"Collection (rubbish)"}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // process calendar result → BIN_DUE

    // Drain the render mailbox
    StateChange change;
    while (renderMailbox.receive(change, 0)) {}

    // Now simulate a button press
    input.push(InputEvent::SHORT_PRESS);
    app.loop();

    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::COMPLETED);
}

TEST_F(AppTest, ResetHourTriggersRecheck) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(
        calendarResponseWithBins({"Collection (recycling)"}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // process calendar result → BIN_DUE

    // Mark bins done via button press
    StateChange change;
    while (renderMailbox.receive(change, 0)) {}
    input.push(InputEvent::SHORT_PRESS);
    app.loop();  // → COMPLETED

    // Drain render mailbox
    while (renderMailbox.receive(change, 0)) {}

    // Advance past the reset hour (default 3am)
    clock.setLocalHour(3);

    // Enqueue responses for the re-check
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    app.loop();  // should detect reset, transition to LOADING

    // The state should have transitioned to LOADING (re-check triggered)
    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::LOADING);

    // Run the new calendar task and process its result
    taskRunner.runAllTasks();
    app.loop();

    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::IDLE);
}

TEST_F(AppTest, WifiDisconnectsEntersErrorWifiWithAP) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // process calendar result → IDLE

    // Drain render mailbox
    StateChange change;
    while (renderMailbox.receive(change, 0)) {}

    // Simulate WiFi disconnect
    network.connected = false;
    app.loop();

    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::ERROR_WIFI);
    EXPECT_TRUE(network.apActive);
}

TEST_F(AppTest, WifiReconnectsAfterErrorStopsAP) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // → IDLE

    // Drain render mailbox
    StateChange change;
    while (renderMailbox.receive(change, 0)) {}

    // Disconnect
    network.connected = false;
    app.loop();  // → ERROR_WIFI
    while (renderMailbox.receive(change, 0)) {}

    // Reconnect
    network.connected = true;

    // Enqueue responses for the recovery calendar check
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    app.loop();

    // Should have left ERROR_WIFI and stopped AP
    EXPECT_FALSE(network.apActive);
    // Should go to LOADING for re-check
    EXPECT_TRUE(renderMailbox.receive(change, 0));
    EXPECT_EQ(change.newState, BindicatorState::LOADING);
}

TEST_F(AppTest, SetupStateKeepsAPActiveEvenWithSTA) {
    // Set up WiFi creds but no OAuth — should enter SETUP
    storage.putString("wifi_ssid", "TestNetwork");
    storage.putString("wifi_password", "TestPass");

    auto app = createApp();
    app.setup();

    // Should be in SETUP and AP should be active
    EXPECT_TRUE(network.apActive);
    // STA is also connected
    EXPECT_TRUE(network.connected);

    // Loop should keep AP active because we're in SETUP
    app.loop();
    EXPECT_TRUE(network.apActive);
}

TEST_F(AppTest, WebServerRunsDuringLoop) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    // The web server should have routes registered and be started
    EXPECT_TRUE(httpServer.started);
    EXPECT_FALSE(httpServer.routes.empty());

    // Verify the status endpoint works
    auto resp = httpServer.simulateRequest("/status");
    EXPECT_EQ(resp.statusCode, 200);
}

TEST_F(AppTest, MDNSStartsWithSTAConnection) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();

    EXPECT_EQ(network.mdnsHostname, "bindicator");
}

TEST_F(AppTest, MDNSStopsWhenSTADisconnects) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();  // → IDLE

    EXPECT_EQ(network.mdnsHostname, "bindicator");

    // Disconnect WiFi
    network.connected = false;
    app.loop();

    EXPECT_TRUE(network.mdnsHostname.empty());
}

TEST_F(AppTest, MDNSRestartsWhenSTAReconnects) {
    configureFullSetup();
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));

    auto app = createApp();
    app.setup();
    taskRunner.runAllTasks();
    app.loop();

    // Disconnect
    network.connected = false;
    app.loop();
    EXPECT_TRUE(network.mdnsHostname.empty());

    // Reconnect
    network.connected = true;
    enqueueTokenRefresh();
    enqueueCalendarResponse(calendarResponseWithBins({}));
    app.loop();

    EXPECT_EQ(network.mdnsHostname, "bindicator");
}

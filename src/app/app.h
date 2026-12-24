// ABOUTME: Top-level container that wires all services and platform abstractions
// ABOUTME: Manages lifecycle, periodic calendar polling, error retries, and config changes
#pragma once
#ifndef BINDICATOR_SRC_APP_APP_H
#define BINDICATOR_SRC_APP_APP_H

#include "src/platform/display.h"
#include "src/platform/network.h"
#include "src/platform/http_server.h"
#include "src/platform/storage.h"
#include "src/platform/input.h"
#include "src/platform/clock.h"
#include "src/platform/task_runner.h"
#include "src/platform/log.h"
#include "src/platform/mailbox.h"
#include "src/platform/firmware_updater.h"
#include "src/app/calendar_result.h"
#include "src/app/retry_policy.h"
#include "src/app/state_change.h"
#include "src/services/config_service.h"
#include "src/services/auth_service.h"
#include "src/services/calendar_service.h"
#include "src/services/web_server.h"
#include "src/app/bindicator.h"
#include "src/app/renderer.h"
#include <atomic>
#include <memory>
#include <string>

namespace bindicator {

struct OAuthCredentials {
    std::string clientId = "placeholder-client-id";
    std::string clientSecret = "placeholder-client-secret";
    std::string redirectUri = "placeholder-redirect-uri";
};

class App {
public:
    App(Display& display, Network& network, HttpServer& httpServer,
        Storage& storage, Input& input, Clock& clock,
        TaskRunner& taskRunner, Log& log,
        Mailbox<CalendarResult>& calendarMailbox,
        FirmwareUpdater& firmwareUpdater,
        OAuthCredentials credentials = {});

    void setup();
    void loop();

    // Read-only state access for tests and diagnostics
    BindicatorState getState() const;
    std::vector<BinType> getDueBins() const;

    static const uint32_t CALENDAR_POLL_INTERVAL_MS = 15u * 60u * 1000u;  // 15 minutes
    static const uint32_t OTA_REBOOT_DELAY_MS = 500u;
    static const uint32_t OTA_ERROR_DISPLAY_MS = 2000u;
    static const uint32_t ROLLBACK_CONFIRM_DELAY_MS = 10000u;

private:
    Display& display_;
    Network& network_;
    HttpServer& httpServer_;
    Storage& storage_;
    Input& input_;
    Clock& clock_;
    TaskRunner& taskRunner_;
    Log& log_;
    Mailbox<CalendarResult>& calendarMailbox_;
    FirmwareUpdater& firmwareUpdater_;
    OAuthCredentials credentials_;

    // Services — created in setup(), order matters for dependencies
    std::unique_ptr<ConfigService> config_;
    std::unique_ptr<AuthService> auth_;
    std::unique_ptr<CalendarService> calendar_;
    std::unique_ptr<Bindicator> bindicator_;
    std::unique_ptr<WebServer> webServer_;
    std::unique_ptr<Renderer> renderer_;

    // Runtime state tracking
    BindicatorState lastState_ = BindicatorState::LOADING;
    bool staWasConnected_ = false;
    bool apActive_ = false;

    // Periodic polling & exponential backoff retries
    RetryPolicy retryPolicy_;
    std::atomic<bool> calendarCheckInFlight_{false};
    uint32_t lastCalendarCheckMs_ = 0;
    bool hasCheckedCalendar_ = false;
    int apiRetryAttempt_ = 0;
    uint32_t nextApiRetryMs_ = 0;
    int wifiRetryAttempt_ = 0;
    uint32_t nextWifiRetryMs_ = 0;

    // Pending actions requested from WebServer handlers (processed in loop())
    bool wifiReconnectPending_ = false;
    bool configUpdatedPending_ = false;
    bool oauthCompletedPending_ = false;
    bool manualCheckPending_ = false;

    // OTA update & rollback confirmation state
    bool otaInProgress_ = false;
    bool rebootPending_ = false;
    uint32_t rebootAtMs_ = 0;
    bool otaErrorDisplayActive_ = false;
    uint32_t otaErrorClearAtMs_ = 0;
    bool firmwareValidated_ = false;
    bool healthyTimerActive_ = false;
    uint32_t healthySinceMs_ = 0;

    void startCalendarTask();
    void notifyRenderer(BindicatorState oldState);
    void ensureAPStarted();
    void ensureAPStopped();
    void handleButtonEvent(InputEvent event);
    void handlePendingWebActions();
    void handleCalendarResult(const CalendarResult& result);
    void handleWifiMonitoring();
    void handlePeriodicPollingAndRetries();
    void handleFirmwareValidation();
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_APP_H

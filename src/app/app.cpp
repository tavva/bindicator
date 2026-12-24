// ABOUTME: App container wiring — creates services, schedules polling/retries, runs main loop
// ABOUTME: Manages WiFi/AP/mDNS state, reboot recovery, button input, and live web config
#include "src/app/app.h"

namespace bindicator {

App::App(Display& display, Network& network, HttpServer& httpServer,
         Storage& storage, Input& input, Clock& clock,
         TaskRunner& taskRunner, Log& log,
         Mailbox<CalendarResult>& calendarMailbox,
         FirmwareUpdater& firmwareUpdater,
         OAuthCredentials credentials)
    : display_(display), network_(network), httpServer_(httpServer),
      storage_(storage), input_(input), clock_(clock),
      taskRunner_(taskRunner), log_(log),
      calendarMailbox_(calendarMailbox), firmwareUpdater_(firmwareUpdater),
      credentials_(std::move(credentials)) {}

void App::setup() {
    // 1. Create ConfigService, apply timezone to clock
    config_ = std::make_unique<ConfigService>(storage_, log_);
    clock_.setTimezone(config_->getTimezone());

    // 2. Attempt WiFi connection if credentials exist
    bool wifiConnected = false;
    std::string ssid = config_->getWifiSSID();
    std::string password = config_->getWifiPassword();
    if (!ssid.empty() && !password.empty()) {
        wifiConnected = network_.connect(ssid, password);
        if (wifiConnected) {
            clock_.syncTime();
            network_.startMDNS("bindicator");
            staWasConnected_ = true;
        }
    }

    if (!wifiConnected) {
        ensureAPStarted();
    }

    // 3. Create AuthService and CalendarService
    auth_ = std::make_unique<AuthService>(
        network_, storage_, clock_, log_,
        credentials_.clientId, credentials_.clientSecret, credentials_.redirectUri);
    calendar_ = std::make_unique<CalendarService>(
        network_, *auth_, *config_, clock_, log_);

    // 4. Create Bindicator state machine and restore persisted state
    bindicator_ = std::make_unique<Bindicator>(clock_, *config_, storage_);
    bindicator_->restore();
    lastState_ = bindicator_->getState();

    // 5. Determine initial state based on config, connectivity, and restored state
    if (!config_->isConfigured()) {
        bindicator_->transitionTo(BindicatorState::SETUP);
        ensureAPStarted();
    } else if (!wifiConnected) {
        bindicator_->transitionTo(BindicatorState::ERROR_WIFI);
        ensureAPStarted();
        wifiRetryAttempt_ = 0;
        nextWifiRetryMs_ = clock_.millis() + retryPolicy_.delayForAttempt(0);
    } else {
        // Configured and connected to WiFi
        if (bindicator_->getState() == BindicatorState::COMPLETED) {
            if (bindicator_->shouldReset()) {
                bindicator_->transitionTo(BindicatorState::LOADING);
            }
        } else if (bindicator_->getState() != BindicatorState::BIN_DUE) {
            bindicator_->transitionTo(BindicatorState::LOADING);
        }
    }

    // 6. Create WebServer with live update callbacks, start HTTP server
    WebServerCallbacks callbacks;
    callbacks.onWifiUpdated = [this]() { wifiReconnectPending_ = true; };
    callbacks.onOAuthCompleted = [this]() { oauthCompletedPending_ = true; };
    callbacks.onConfigUpdated = [this]() { configUpdatedPending_ = true; };
    callbacks.onCheckRequested = [this]() { manualCheckPending_ = true; };
    callbacks.onMarkDone = [this]() {
        if (bindicator_->getState() == BindicatorState::BIN_DUE) {
            BindicatorState old = bindicator_->getState();
            bindicator_->markBinsDone();
            if (bindicator_->getState() != old) {
                notifyRenderer(old);
            }
        }
    };
    callbacks.onUndoDone = [this]() {
        if (bindicator_->getState() == BindicatorState::COMPLETED) {
            BindicatorState old = bindicator_->getState();
            bindicator_->undoBinsDone();
            if (bindicator_->getState() != old) {
                notifyRenderer(old);
            }
        }
    };
    callbacks.onOtaStart = [this]() -> bool {
        if (otaInProgress_ || calendarCheckInFlight_.load()) {
            return false;
        }
        otaInProgress_ = true;
        otaErrorDisplayActive_ = false;
        return true;
    };
    callbacks.onOtaProgress = [this](size_t written, size_t total) {
        if (renderer_) {
            renderer_->renderOtaProgress(written, total);
        }
    };
    callbacks.onOtaFinish = [this](bool success) {
        if (success) {
            if (renderer_) {
                renderer_->renderOtaResult(true);
            }
            rebootPending_ = true;
            rebootAtMs_ = clock_.millis() + OTA_REBOOT_DELAY_MS;
        } else {
            otaInProgress_ = false;
            if (renderer_) {
                renderer_->renderOtaResult(false);
            }
            otaErrorDisplayActive_ = true;
            otaErrorClearAtMs_ = clock_.millis() + OTA_ERROR_DISPLAY_MS;
        }
    };

    webServer_ = std::make_unique<WebServer>(
        httpServer_, network_, *config_, *auth_, *calendar_, *bindicator_,
        firmwareUpdater_, std::move(callbacks));
    httpServer_.begin();

    // 7. Create Renderer and push initial state
    renderer_ = std::make_unique<Renderer>(display_, clock_);
    notifyRenderer(lastState_);

    // 8. Kick off initial calendar check if configured, connected, and not COMPLETED
    if (config_->isConfigured() && wifiConnected &&
        bindicator_->getState() != BindicatorState::COMPLETED) {
        startCalendarTask();
    }
}

void App::loop() {
    // 0. Handle delayed reboot after a successful OTA update
    if (rebootPending_) {
        if (static_cast<int32_t>(clock_.millis() - rebootAtMs_) >= 0) {
            rebootPending_ = false;
            otaInProgress_ = false;
            firmwareUpdater_.reboot();
            renderer_->clearOtaOverride();
        }
        return;
    }

    // Clear temporary red OTA error flash after timeout
    if (otaErrorDisplayActive_ &&
        static_cast<int32_t>(clock_.millis() - otaErrorClearAtMs_) >= 0) {
        otaErrorDisplayActive_ = false;
        renderer_->clearOtaOverride();
    }

    // 1. Poll physical button input
    handleButtonEvent(input_.poll());

    // 2. Process any pending config/OAuth changes triggered from WebServer
    handlePendingWebActions();

    // 3. Read calendar mailbox for results (ignore while in SETUP or OTA)
    CalendarResult result;
    if (calendarMailbox_.receive(result, 0)) {
        if (bindicator_->getState() != BindicatorState::SETUP && !otaInProgress_) {
            handleCalendarResult(result);
        }
    }

    // 4. Check reset hour while COMPLETED
    if (!otaInProgress_ && bindicator_->shouldReset()) {
        BindicatorState old = bindicator_->getState();
        bindicator_->transitionTo(BindicatorState::LOADING);
        notifyRenderer(old);
        startCalendarTask();
    }

    // 5. Monitor WiFi connectivity and handle recovery/reconnection
    handleWifiMonitoring();

    // 6. Periodic calendar polling & API/WiFi error backoff retries (paused during OTA)
    if (!otaInProgress_) {
        handlePeriodicPollingAndRetries();
    }

    // 7. Serve incoming HTTP requests
    httpServer_.handleClient();

    // 8. Drive LED renderer (throttled internally to ~30 FPS)
    renderer_->render();

    // 9. Confirm newly flashed OTA image valid after sustained healthy uptime
    handleFirmwareValidation();
}

BindicatorState App::getState() const {
    return bindicator_ ? bindicator_->getState() : BindicatorState::LOADING;
}

std::vector<BinType> App::getDueBins() const {
    return bindicator_ ? bindicator_->getDueBins() : std::vector<BinType>{};
}

void App::handleButtonEvent(InputEvent event) {
    if (event == InputEvent::NONE) return;

    BindicatorState current = bindicator_->getState();
    if (event == InputEvent::SHORT_PRESS) {
        if (current == BindicatorState::BIN_DUE) {
            bindicator_->markBinsDone();
            if (bindicator_->getState() != current) {
                notifyRenderer(current);
            }
        } else if (current == BindicatorState::COMPLETED) {
            bindicator_->undoBinsDone();
            if (bindicator_->getState() != current) {
                notifyRenderer(current);
            }
        } else if (current == BindicatorState::IDLE) {
            renderer_->triggerWink();
        }
    } else if (event == InputEvent::LONG_PRESS) {
        if (current == BindicatorState::SETUP) {
            if (config_->isConfigured() && network_.isConnected()) {
                ensureAPStopped();
                bindicator_->transitionTo(BindicatorState::LOADING);
                notifyRenderer(current);
                startCalendarTask();
            }
        } else {
            // Long press enters SETUP mode with AP enabled for reconfiguration
            bindicator_->transitionTo(BindicatorState::SETUP);
            ensureAPStarted();
            notifyRenderer(current);
        }
    }
}

void App::handlePendingWebActions() {
    if (wifiReconnectPending_) {
        wifiReconnectPending_ = false;
        std::string ssid = config_->getWifiSSID();
        std::string password = config_->getWifiPassword();
        if (!ssid.empty() && !password.empty()) {
            log_.info("App", "Reconnecting WiFi with updated credentials");
            bool connected = network_.connect(ssid, password);
            if (connected) {
                clock_.syncTime();
                network_.startMDNS("bindicator");
                staWasConnected_ = true;
                wifiRetryAttempt_ = 0;

                if (config_->isConfigured()) {
                    BindicatorState old = bindicator_->getState();
                    ensureAPStopped();
                    bindicator_->transitionTo(BindicatorState::LOADING);
                    notifyRenderer(old);
                    startCalendarTask();
                }
            }
        }
    }

    if (oauthCompletedPending_) {
        oauthCompletedPending_ = false;
        if (config_->isConfigured() && network_.isConnected()) {
            BindicatorState old = bindicator_->getState();
            ensureAPStopped();
            bindicator_->transitionTo(BindicatorState::LOADING);
            notifyRenderer(old);
            startCalendarTask();
        }
    }

    if (configUpdatedPending_) {
        configUpdatedPending_ = false;
        clock_.setTimezone(config_->getTimezone());
        if (config_->isConfigured() && network_.isConnected() &&
            bindicator_->getState() != BindicatorState::SETUP &&
            bindicator_->getState() != BindicatorState::COMPLETED) {
            startCalendarTask();
        }
    }

    if (manualCheckPending_) {
        manualCheckPending_ = false;
        if (config_->isConfigured() && network_.isConnected() &&
            bindicator_->getState() != BindicatorState::SETUP) {
            BindicatorState old = bindicator_->getState();
            if (old != BindicatorState::BIN_DUE) {
                bindicator_->transitionTo(BindicatorState::LOADING);
                notifyRenderer(old);
            }
            startCalendarTask();
        }
    }
}

void App::handleCalendarResult(const CalendarResult& result) {
    BindicatorState old = bindicator_->getState();

    // Never overwrite COMPLETED state from a background poll
    if (old == BindicatorState::COMPLETED) {
        return;
    }

    if (result.success) {
        apiRetryAttempt_ = 0;
        hasCheckedCalendar_ = true;
        lastCalendarCheckMs_ = clock_.millis();

        if (result.dueBins.empty()) {
            bindicator_->transitionTo(BindicatorState::IDLE);
        } else {
            bindicator_->transitionTo(BindicatorState::BIN_DUE, result.dueBins);
        }
        // Always notify renderer on BIN_DUE in case bin colours/list changed
        if (bindicator_->getState() != old ||
            bindicator_->getState() == BindicatorState::BIN_DUE) {
            notifyRenderer(old);
        }
    } else {
        bindicator_->transitionTo(BindicatorState::ERROR_API);
        nextApiRetryMs_ = clock_.millis() + retryPolicy_.delayForAttempt(apiRetryAttempt_);
        apiRetryAttempt_++;
        if (bindicator_->getState() != old) {
            notifyRenderer(old);
        }
    }
}

void App::handleWifiMonitoring() {
    bool staConnected = network_.isConnected();
    if (bindicator_->getState() != BindicatorState::SETUP) {
        if (!staConnected && staWasConnected_) {
            BindicatorState old = bindicator_->getState();
            bindicator_->transitionTo(BindicatorState::ERROR_WIFI);
            network_.stopMDNS();
            ensureAPStarted();
            wifiRetryAttempt_ = 0;
            nextWifiRetryMs_ = clock_.millis() + retryPolicy_.delayForAttempt(0);
            notifyRenderer(old);
        } else if (staConnected && !staWasConnected_) {
            BindicatorState old = bindicator_->getState();
            ensureAPStopped();
            network_.startMDNS("bindicator");
            clock_.syncTime();
            wifiRetryAttempt_ = 0;
            if (old != BindicatorState::COMPLETED) {
                bindicator_->transitionTo(BindicatorState::LOADING);
                notifyRenderer(old);
                if (config_->isConfigured()) {
                    startCalendarTask();
                }
            }
        }
    }
    staWasConnected_ = staConnected;
}

void App::handlePeriodicPollingAndRetries() {
    uint32_t now = clock_.millis();
    BindicatorState state = bindicator_->getState();

    if (state == BindicatorState::SETUP) {
        return;
    }

    if (state == BindicatorState::ERROR_WIFI) {
        if (static_cast<int32_t>(now - nextWifiRetryMs_) >= 0) {
            std::string ssid = config_->getWifiSSID();
            std::string password = config_->getWifiPassword();
            if (!ssid.empty() && !password.empty()) {
                log_.info("App", "Attempting WiFi reconnection");
                if (network_.connect(ssid, password)) {
                    ensureAPStopped();
                    network_.startMDNS("bindicator");
                    clock_.syncTime();
                    staWasConnected_ = true;
                    wifiRetryAttempt_ = 0;
                    bindicator_->transitionTo(BindicatorState::LOADING);
                    notifyRenderer(state);
                    startCalendarTask();
                    return;
                }
            }
            wifiRetryAttempt_++;
            nextWifiRetryMs_ = now + retryPolicy_.delayForAttempt(wifiRetryAttempt_);
        }
        return;
    }

    if (state == BindicatorState::ERROR_API) {
        if (network_.isConnected() && static_cast<int32_t>(now - nextApiRetryMs_) >= 0) {
            log_.info("App", "Retrying calendar check after API error");
            startCalendarTask();
        }
        return;
    }

    if ((state == BindicatorState::IDLE || state == BindicatorState::BIN_DUE) &&
        config_->isConfigured() && network_.isConnected()) {
        if (!hasCheckedCalendar_ || (now - lastCalendarCheckMs_) >= CALENDAR_POLL_INTERVAL_MS) {
            startCalendarTask();
        }
    }
}

void App::startCalendarTask() {
    if (otaInProgress_) {
        return;
    }
    bool expected = false;
    if (!calendarCheckInFlight_.compare_exchange_strong(expected, true)) {
        return;  // Already a calendar check running
    }

    CalendarService* cal = calendar_.get();
    Mailbox<CalendarResult>* mailbox = &calendarMailbox_;
    std::atomic<bool>* inFlight = &calendarCheckInFlight_;

    taskRunner_.createTask([cal, mailbox, inFlight]() {
        CalendarResult result = cal->checkToday();
        mailbox->send(result);
        inFlight->store(false);
    }, "calendar", 0, 1);
}

void App::notifyRenderer(BindicatorState oldState) {
    StateChange change;
    change.oldState = oldState;
    change.newState = bindicator_->getState();
    change.binTypes = bindicator_->getDueBins();
    lastState_ = change.newState;
    renderer_->update(change);
}

void App::ensureAPStarted() {
    if (!apActive_) {
        network_.startAP("Bindicator Setup");
        apActive_ = true;
    }
}

void App::ensureAPStopped() {
    if (apActive_) {
        network_.stopAP();
        apActive_ = false;
    }
}

void App::handleFirmwareValidation() {
    if (firmwareValidated_) {
        return;
    }

    bool healthy = config_->isConfigured() ? network_.isConnected() : apActive_;
    if (!healthy) {
        healthyTimerActive_ = false;
        return;
    }

    uint32_t now = clock_.millis();
    if (!healthyTimerActive_) {
        healthyTimerActive_ = true;
        healthySinceMs_ = now;
        return;
    }

    if ((now - healthySinceMs_) >= ROLLBACK_CONFIRM_DELAY_MS) {
        firmwareValidated_ = true;
        firmwareUpdater_.markCurrentFirmwareValid();
    }
}

}  // namespace bindicator

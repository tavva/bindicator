// ABOUTME: App container wiring — creates services, starts tasks, runs main loop
// ABOUTME: Manages WiFi/AP/mDNS state and forwards events between components
#include "app/app.h"

// Placeholder OAuth credentials — replaced by secrets.h in ESP32 builds
static const char* OAUTH_CLIENT_ID = "placeholder-client-id";
static const char* OAUTH_CLIENT_SECRET = "placeholder-client-secret";
static const char* OAUTH_REDIRECT_URI = "placeholder-redirect-uri";

App::App(Display& display, Network& network, HttpServer& httpServer,
         Storage& storage, Input& input, Clock& clock,
         TaskRunner& taskRunner, Log& log,
         Mailbox<CalendarResult>& calendarMailbox,
         Mailbox<StateChange>& renderMailbox)
    : display_(display), network_(network), httpServer_(httpServer),
      storage_(storage), input_(input), clock_(clock),
      taskRunner_(taskRunner), log_(log),
      calendarMailbox_(calendarMailbox), renderMailbox_(renderMailbox) {}

void App::setup() {
    // 1. Create ConfigService, read timezone, set clock timezone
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
        network_.startAP("Bindicator Setup");
    }

    // 3. Create AuthService, CalendarService
    auth_ = std::make_unique<AuthService>(
        network_, storage_, clock_, log_,
        OAUTH_CLIENT_ID, OAUTH_CLIENT_SECRET, OAUTH_REDIRECT_URI);
    calendar_ = std::make_unique<CalendarService>(
        network_, *auth_, *config_, clock_, log_);

    // 4. Create Bindicator state machine
    bindicator_ = std::make_unique<Bindicator>(clock_, *config_, storage_);
    lastState_ = bindicator_->getState();

    // 5. If not fully configured, enter SETUP
    if (!config_->isConfigured()) {
        bindicator_->transitionTo(BindicatorState::SETUP);
        if (!network_.isConnected()) {
            // AP already started above
        } else {
            // STA connected but not fully configured — need AP too
            network_.startAP("Bindicator Setup");
        }
    }

    // 6. Create WebServer, register routes, start HTTP
    webServer_ = std::make_unique<WebServer>(
        httpServer_, *config_, *auth_, *calendar_, *bindicator_);
    httpServer_.begin();

    // 7. Create Renderer
    renderer_ = std::make_unique<Renderer>(display_, clock_);

    // 8. Start calendar task only if fully configured
    if (config_->isConfigured()) {
        startCalendarTask();
    }

    // Push initial state to render mailbox if state changed during setup
    if (bindicator_->getState() != lastState_) {
        pushStateChange(lastState_);
        lastState_ = bindicator_->getState();
    }
}

void App::loop() {
    // 1. Poll input for button events
    InputEvent event = input_.poll();
    if (event == InputEvent::SHORT_PRESS) {
        BindicatorState current = bindicator_->getState();
        if (current == BindicatorState::BIN_DUE) {
            BindicatorState old = bindicator_->getState();
            bindicator_->markBinsDone();
            if (bindicator_->getState() != old) {
                pushStateChange(old);
                lastState_ = bindicator_->getState();
            }
        }
    }

    // 2. Read calendar mailbox for results (ignore while in SETUP)
    CalendarResult result;
    if (bindicator_->getState() != BindicatorState::SETUP &&
        calendarMailbox_.receive(result, 0)) {
        BindicatorState old = bindicator_->getState();
        if (result.success) {
            if (result.dueBins.empty()) {
                bindicator_->transitionTo(BindicatorState::IDLE);
            } else {
                bindicator_->transitionTo(BindicatorState::BIN_DUE,
                                          result.dueBins);
            }
        } else {
            bindicator_->transitionTo(BindicatorState::ERROR_API);
        }
        if (bindicator_->getState() != old) {
            pushStateChange(old);
            lastState_ = bindicator_->getState();
        }
    }

    // 3. Check reset hour
    if (bindicator_->shouldReset()) {
        BindicatorState old = bindicator_->getState();
        bindicator_->transitionTo(BindicatorState::LOADING);
        pushStateChange(old);
        lastState_ = bindicator_->getState();

        // Trigger immediate re-check
        startCalendarTask();
    }

    // 4. Check WiFi connectivity
    bool staConnected = network_.isConnected();
    if (bindicator_->getState() != BindicatorState::SETUP) {
        if (!staConnected && staWasConnected_) {
            // WiFi lost
            BindicatorState old = bindicator_->getState();
            bindicator_->transitionTo(BindicatorState::ERROR_WIFI);
            network_.stopMDNS();
            network_.startAP("Bindicator Setup");
            pushStateChange(old);
            lastState_ = bindicator_->getState();
        } else if (staConnected && !staWasConnected_) {
            // WiFi recovered
            BindicatorState old = bindicator_->getState();
            network_.stopAP();
            network_.startMDNS("bindicator");
            bindicator_->transitionTo(BindicatorState::LOADING);
            pushStateChange(old);
            lastState_ = bindicator_->getState();
        }
    }
    staWasConnected_ = staConnected;

    // 5. Manage AP: active in SETUP and ERROR_WIFI, off otherwise
    // (handled above during transitions)

    // 6. httpServer.handleClient()
    httpServer_.handleClient();

    // 7. Drive renderer — render current frame
    renderer_->render();
}

void App::startCalendarTask() {
    CalendarService* cal = calendar_.get();
    Mailbox<CalendarResult>* mailbox = &calendarMailbox_;

    taskRunner_.createTask([cal, mailbox]() {
        CalendarResult result = cal->checkToday();
        mailbox->send(result);
    }, "calendar", 0, 1);
}

void App::pushStateChange(BindicatorState oldState) {
    StateChange change;
    change.oldState = oldState;
    change.newState = bindicator_->getState();
    change.binTypes = bindicator_->getDueBins();
    renderMailbox_.send(change);
    renderer_->update(change);
}

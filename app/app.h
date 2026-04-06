// ABOUTME: Top-level container that wires all services and platform abstractions
// ABOUTME: The only place that knows about concrete types
#pragma once

#include "platform/display.h"
#include "platform/network.h"
#include "platform/http_server.h"
#include "platform/storage.h"
#include "platform/input.h"
#include "platform/clock.h"
#include "platform/task_runner.h"
#include "platform/log.h"
#include "platform/mailbox.h"
#include "app/calendar_result.h"
#include "app/state_change.h"
#include "services/config_service.h"
#include "services/auth_service.h"
#include "services/calendar_service.h"
#include "services/web_server.h"
#include "app/bindicator.h"
#include "app/renderer.h"
#include <memory>

class App {
public:
    App(Display& display, Network& network, HttpServer& httpServer,
        Storage& storage, Input& input, Clock& clock,
        TaskRunner& taskRunner, Log& log,
        Mailbox<CalendarResult>& calendarMailbox,
        Mailbox<StateChange>& renderMailbox);

    void setup();
    void loop();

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
    Mailbox<StateChange>& renderMailbox_;

    // Services — created in setup(), order matters for dependencies
    std::unique_ptr<ConfigService> config_;
    std::unique_ptr<AuthService> auth_;
    std::unique_ptr<CalendarService> calendar_;
    std::unique_ptr<Bindicator> bindicator_;
    std::unique_ptr<WebServer> webServer_;
    std::unique_ptr<Renderer> renderer_;

    // Track state for change detection
    BindicatorState lastState_ = BindicatorState::LOADING;
    bool staWasConnected_ = false;

    void startCalendarTask();
    void pushStateChange(BindicatorState oldState);
};

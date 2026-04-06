// ABOUTME: Registers HTTP routes for setup UI, config API, and status
// ABOUTME: Delegates to ConfigService, AuthService, CalendarService, and StateProvider
#pragma once

#include "platform/http_server.h"
#include "services/config_service.h"
#include "services/auth_service.h"
#include "services/calendar_service.h"
#include "app/state_provider.h"

class WebServer {
public:
    WebServer(HttpServer& httpServer, ConfigService& config,
              AuthService& auth, CalendarService& calendar,
              StateProvider& stateProvider);

private:
    HttpServer& httpServer_;
    ConfigService& config_;
    AuthService& auth_;
    CalendarService& calendar_;
    StateProvider& stateProvider_;

    void registerRoutes();
};

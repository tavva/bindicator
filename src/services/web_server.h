// ABOUTME: Registers HTTP routes for setup UI, config API, and status
// ABOUTME: Delegates to ConfigService, AuthService, CalendarService, and StateProvider
#pragma once
#ifndef BINDICATOR_SRC_SERVICES_WEB_SERVER_H
#define BINDICATOR_SRC_SERVICES_WEB_SERVER_H

#include "src/platform/http_server.h"
#include "src/platform/network.h"
#include "src/services/config_service.h"
#include "src/services/auth_service.h"
#include "src/services/calendar_service.h"
#include "src/app/state_provider.h"
#include <functional>

namespace bindicator {

struct WebServerCallbacks {
    std::function<void()> onWifiUpdated;
    std::function<void()> onOAuthCompleted;
    std::function<void()> onConfigUpdated;
    std::function<void()> onCheckRequested;
    std::function<void()> onMarkDone;
    std::function<void()> onUndoDone;
};

class WebServer {
public:
    WebServer(HttpServer& httpServer, Network& network, ConfigService& config,
              AuthService& auth, CalendarService& calendar,
              StateProvider& stateProvider,
              WebServerCallbacks callbacks = {});

private:
    HttpServer& httpServer_;
    Network& network_;
    ConfigService& config_;
    AuthService& auth_;
    CalendarService& calendar_;
    StateProvider& stateProvider_;
    WebServerCallbacks callbacks_;

    void registerRoutes();
    std::string resolveDeviceHost(const HttpRequest& req) const;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_SERVICES_WEB_SERVER_H

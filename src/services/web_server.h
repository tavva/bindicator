// ABOUTME: Registers HTTP routes for setup UI, config API, and status
// ABOUTME: Delegates to ConfigService, AuthService, CalendarService, and StateProvider
#pragma once
#ifndef BINDICATOR_SRC_SERVICES_WEB_SERVER_H
#define BINDICATOR_SRC_SERVICES_WEB_SERVER_H

#include "src/platform/http_server.h"
#include "src/platform/network.h"
#include "src/platform/firmware_updater.h"
#include "src/services/config_service.h"
#include "src/services/auth_service.h"
#include "src/services/calendar_service.h"
#include "src/app/state_provider.h"
#include <cstddef>
#include <functional>
#include <string>

namespace bindicator {

struct WebServerCallbacks {
    std::function<void()> onWifiUpdated;
    std::function<void()> onOAuthCompleted;
    std::function<void()> onConfigUpdated;
    std::function<void()> onCheckRequested;
    std::function<void()> onMarkDone;
    std::function<void()> onUndoDone;
    std::function<bool()> onOtaStart;
    std::function<void(size_t written, size_t total)> onOtaProgress;
    std::function<void(bool success)> onOtaFinish;
};

class WebServer {
public:
    WebServer(HttpServer& httpServer, Network& network, ConfigService& config,
              AuthService& auth, CalendarService& calendar,
              StateProvider& stateProvider, FirmwareUpdater& firmwareUpdater,
              WebServerCallbacks callbacks = {});

private:
    HttpServer& httpServer_;
    Network& network_;
    ConfigService& config_;
    AuthService& auth_;
    CalendarService& calendar_;
    StateProvider& stateProvider_;
    FirmwareUpdater& firmwareUpdater_;
    WebServerCallbacks callbacks_;

    // Per-upload OTA transfer state
    bool otaStarted_ = false;
    bool otaActive_ = false;
    bool otaFailed_ = false;
    bool otaFinishedNotified_ = false;
    int otaErrorStatus_ = 500;
    std::string otaError_;
    size_t otaBytesWritten_ = 0;
    size_t otaExpectedSize_ = 0;

    void registerRoutes();
    void handleOtaChunk(const UploadChunk& chunk);
    HttpResponse handleOtaComplete(const HttpRequest& req);
    std::string resolveDeviceHost(const HttpRequest& req) const;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_SERVICES_WEB_SERVER_H

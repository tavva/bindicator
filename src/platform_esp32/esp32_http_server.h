// ABOUTME: ESP32 HTTP server wrapping the Arduino WebServer library
// ABOUTME: Routes are registered with on() and dispatched via handleClient()
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_HTTP_SERVER_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_HTTP_SERVER_H

#include <WebServer.h>
#include "src/platform/http_server.h"
#include <vector>

namespace bindicator {

class Esp32HttpServer : public HttpServer {
public:
    ~Esp32HttpServer() override;

    void on(const std::string& path, const std::string& method,
            RouteHandler handler) override;
    void onUpload(const std::string& path, const std::string& method,
                  RouteHandler finishHandler,
                  UploadHandler uploadHandler) override;
    void handleClient() override;
    void begin(uint16_t port = 80) override;

private:
    ::WebServer* server_ = nullptr;
    uint16_t port_ = 80;

    struct Route {
        std::string path;
        std::string method;
        RouteHandler handler;
    };

    struct UploadRoute {
        std::string path;
        std::string method;
        RouteHandler finishHandler;
        UploadHandler uploadHandler;
    };

    std::vector<Route> routes_;
    std::vector<UploadRoute> uploadRoutes_;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_HTTP_SERVER_H

// ABOUTME: ESP32 HTTP server wrapping the Arduino WebServer library
// ABOUTME: Routes are registered with on() and dispatched via handleClient()
#pragma once

#include <WebServer.h>
#include "platform/http_server.h"
#include <vector>

class Esp32HttpServer : public HttpServer {
public:
    void on(const std::string& path, const std::string& method,
            RouteHandler handler) override;
    void handleClient() override;
    void begin(uint16_t port = 80) override;

private:
    WebServer* server_ = nullptr;
    uint16_t port_ = 80;

    struct Route {
        std::string path;
        std::string method;
        RouteHandler handler;
    };

    std::vector<Route> routes_;
};

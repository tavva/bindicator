// ABOUTME: Stub HTTP server for the simulator — routes are recorded but never called
// ABOUTME: The simulator doesn't serve HTTP; begin() logs and handleClient() is a no-op
#pragma once

#include "platform/http_server.h"
#include "platform/log.h"
#include <vector>

class SimHttpServer : public HttpServer {
public:
    explicit SimHttpServer(Log& log);

    void on(const std::string& path, const std::string& method,
            RouteHandler handler) override;
    void handleClient() override;
    void begin(uint16_t port = 80) override;

private:
    Log& log_;

    struct Route {
        std::string path;
        std::string method;
        RouteHandler handler;
    };

    std::vector<Route> routes_;
};

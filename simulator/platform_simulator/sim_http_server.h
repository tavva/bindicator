// ABOUTME: Localhost POSIX socket HTTP server for the desktop simulator
// ABOUTME: Serves the real WebServer routes so setup and custom bins UI work in a browser
#pragma once

#include "src/platform/http_server.h"
#include "src/platform/log.h"
#include <vector>

namespace bindicator {

class SimHttpServer : public HttpServer {
public:
    explicit SimHttpServer(Log& log, uint16_t defaultPort = 8080);
    ~SimHttpServer() override;

    void on(const std::string& path, const std::string& method,
            RouteHandler handler) override;
    void onUpload(const std::string& path, const std::string& method,
                  RouteHandler finishHandler,
                  UploadHandler uploadHandler) override;
    void handleClient() override;
    void begin(uint16_t port = 80) override;

    uint16_t listenPort() const { return port_; }

private:
    Log& log_;
    uint16_t defaultPort_;
    uint16_t port_ = 8080;
    int listenFd_ = -1;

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

    void serveClient(int clientFd);
};

}  // namespace bindicator

// ABOUTME: Stub HTTP server recording routes but never dispatching
// ABOUTME: Keeps the App wiring happy without real socket I/O
#include "sim_http_server.h"
#include <string>

SimHttpServer::SimHttpServer(Log& log) : log_(log) {}

void SimHttpServer::on(const std::string& path, const std::string& method,
                        RouteHandler handler) {
    routes_.push_back({path, method, handler});
}

void SimHttpServer::handleClient() {
    // No-op — the simulator doesn't serve HTTP
}

void SimHttpServer::begin(uint16_t port) {
    log_.info("SimHttpServer",
              ("begin (no-op) on port " + std::to_string(port) +
               ", " + std::to_string(routes_.size()) + " routes registered").c_str());
}

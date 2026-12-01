// ABOUTME: Records registered routes and simulates incoming HTTP requests
// ABOUTME: Call simulateRequest() in tests to trigger route handlers
#pragma once

#include "src/platform/http_server.h"
#include <map>
#include <string>

namespace bindicator {

class FakeHttpServer : public HttpServer {
public:
    struct Route {
        std::string method;
        RouteHandler handler;
    };
    std::map<std::string, Route> routes;
    bool started = false;
    uint16_t port = 0;

    void on(const std::string& path, const std::string& method,
            RouteHandler handler) override {
        routes[method + " " + path] = {method, handler};
    }

    void handleClient() override {}

    void begin(uint16_t p = 80) override {
        started = true;
        port = p;
    }

    HttpResponse simulateRequest(const std::string& fullPath,
                                 const std::string& method = "GET",
                                 const std::string& body = "",
                                 const Headers& headers = {}) {
        std::string path = fullPath;
        std::map<std::string, std::string> params;
        auto qPos = fullPath.find('?');
        if (qPos != std::string::npos) {
            path = fullPath.substr(0, qPos);
            std::string query = fullPath.substr(qPos + 1);
            size_t pos = 0;
            while (pos < query.size()) {
                size_t ampPos = query.find('&', pos);
                std::string pair = query.substr(pos,
                    ampPos == std::string::npos ? std::string::npos : ampPos - pos);
                auto eqPos = pair.find('=');
                if (eqPos != std::string::npos) {
                    params[pair.substr(0, eqPos)] = pair.substr(eqPos + 1);
                }
                pos = (ampPos == std::string::npos) ? query.size() : ampPos + 1;
            }
        }

        auto it = routes.find(method + " " + path);
        if (it == routes.end()) return {404, "Not found"};
        HttpRequest req;
        req.method = method;
        req.path = path;
        req.body = body;
        req.headers = headers;
        req.params = params;
        return it->second.handler(req);
    }
};

}  // namespace bindicator

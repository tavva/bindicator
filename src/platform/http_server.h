// ABOUTME: Abstract interface for serving HTTP requests
// ABOUTME: Separated from Network because client and server HTTP are distinct concerns
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_HTTP_SERVER_H
#define BINDICATOR_SRC_PLATFORM_HTTP_SERVER_H

#include <string>
#include <map>
#include <functional>
#include <cstdint>
#include "src/platform/network.h"

namespace bindicator {

struct HttpRequest {
    std::string method;
    std::string path;
    std::string body;
    Headers headers;
    std::map<std::string, std::string> params;
};

using RouteHandler = std::function<HttpResponse(const HttpRequest&)>;

class HttpServer {
public:
    virtual void on(const std::string& path, const std::string& method,
                    RouteHandler handler) = 0;
    virtual void handleClient() = 0;
    virtual void begin(uint16_t port = 80) = 0;
    virtual ~HttpServer() = default;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_HTTP_SERVER_H

// ABOUTME: ESP32 HTTP server implementation using Arduino WebServer
// ABOUTME: Translates between Arduino WebServer callbacks and RouteHandler interface
#include "src/platform_esp32/esp32_http_server.h"

namespace bindicator {

Esp32HttpServer::~Esp32HttpServer() {
    if (server_) {
        server_->stop();
        delete server_;
        server_ = nullptr;
    }
}

void Esp32HttpServer::on(const std::string& path, const std::string& method,
                          RouteHandler handler) {
    routes_.push_back({path, method, handler});
}

void Esp32HttpServer::begin(uint16_t port) {
    if (server_) {
        server_->stop();
        delete server_;
        server_ = nullptr;
    }
    port_ = port;
    server_ = new ::WebServer(port_);

    for (auto& route : routes_) {
        RouteHandler h = route.handler;
        ::WebServer* srv = server_;

        HTTPMethod httpMethod = HTTP_GET;
        if (route.method == "POST") httpMethod = HTTP_POST;
        else if (route.method == "PUT") httpMethod = HTTP_PUT;
        else if (route.method == "DELETE") httpMethod = HTTP_DELETE;

        server_->on(route.path.c_str(), httpMethod, [srv, h]() {
            HttpRequest req;
            req.method = (srv->method() == HTTP_GET) ? "GET" :
                         (srv->method() == HTTP_POST) ? "POST" :
                         (srv->method() == HTTP_PUT) ? "PUT" : "DELETE";
            req.path = srv->uri().c_str();
            req.body = srv->arg("plain").c_str();

            for (int i = 0; i < srv->args(); i++) {
                req.params[srv->argName(i).c_str()] = srv->arg(i).c_str();
            }

            for (int i = 0; i < srv->headers(); i++) {
                req.headers[srv->headerName(i).c_str()] = srv->header(i).c_str();
            }

            HttpResponse resp = h(req);
            String contentType;
            if (!resp.contentType.empty()) {
                contentType = resp.contentType.c_str();
            } else if (resp.body.find("<html") != std::string::npos ||
                       resp.body.find("<!DOCTYPE") != std::string::npos) {
                contentType = "text/html; charset=utf-8";
            } else if (!resp.body.empty() &&
                       (resp.body[0] == '{' || resp.body[0] == '[')) {
                contentType = "application/json";
            } else {
                contentType = "text/plain";
            }
            srv->send(resp.statusCode, contentType, resp.body.c_str());
        });
    }

    server_->begin();
}

void Esp32HttpServer::handleClient() {
    if (server_) {
        server_->handleClient();
    }
}

}  // namespace bindicator

// ABOUTME: ESP32 HTTP server implementation using Arduino WebServer
// ABOUTME: Translates between Arduino WebServer callbacks, RouteHandler, and streaming UploadHandler
#include "src/platform_esp32/esp32_http_server.h"
#include <cstdlib>

namespace bindicator {

static HTTPMethod parseHttpMethod(const std::string& method) {
    if (method == "POST") return HTTP_POST;
    if (method == "PUT") return HTTP_PUT;
    if (method == "DELETE") return HTTP_DELETE;
    return HTTP_GET;
}

static HttpRequest buildRequest(::WebServer* srv, bool includeBody) {
    HttpRequest req;
    req.method = (srv->method() == HTTP_GET) ? "GET" :
                 (srv->method() == HTTP_POST) ? "POST" :
                 (srv->method() == HTTP_PUT) ? "PUT" : "DELETE";
    req.path = srv->uri().c_str();
    if (includeBody) {
        req.body = srv->arg("plain").c_str();
    }

    for (int i = 0; i < srv->args(); i++) {
        req.params[srv->argName(i).c_str()] = srv->arg(i).c_str();
    }

    for (int i = 0; i < srv->headers(); i++) {
        req.headers[srv->headerName(i).c_str()] = srv->header(i).c_str();
    }
    return req;
}

static String resolveContentType(const HttpResponse& resp) {
    if (!resp.contentType.empty()) {
        return resp.contentType.c_str();
    }
    if (resp.body.find("<html") != std::string::npos ||
        resp.body.find("<!DOCTYPE") != std::string::npos) {
        return "text/html; charset=utf-8";
    }
    if (!resp.body.empty() && (resp.body[0] == '{' || resp.body[0] == '[')) {
        return "application/json";
    }
    return "text/plain";
}

static size_t parseUploadExpectedSize(::WebServer* srv) {
    String exact = srv->header("X-Firmware-Size");
    if (exact.length() > 0) {
        return static_cast<size_t>(std::strtoul(exact.c_str(), nullptr, 10));
    }
    String cl = srv->header("Content-Length");
    if (cl.length() > 0) {
        return static_cast<size_t>(std::strtoul(cl.c_str(), nullptr, 10));
    }
    return 0;
}

Esp32HttpServer::~Esp32HttpServer() {
    if (server_) {
        server_->stop();
        delete server_;
        server_ = nullptr;
    }
}

void Esp32HttpServer::on(const std::string& path, const std::string& method,
                          RouteHandler handler) {
    routes_.push_back({path, method, std::move(handler)});
}

void Esp32HttpServer::onUpload(const std::string& path, const std::string& method,
                               RouteHandler finishHandler,
                               UploadHandler uploadHandler) {
    uploadRoutes_.push_back({path, method, std::move(finishHandler), std::move(uploadHandler)});
}

void Esp32HttpServer::begin(uint16_t port) {
    if (server_) {
        server_->stop();
        delete server_;
        server_ = nullptr;
    }
    port_ = port;
    server_ = new ::WebServer(port_);

    static const char* kCollectedHeaders[] = {"Host", "Content-Length", "X-Firmware-Size"};
    server_->collectHeaders(kCollectedHeaders, sizeof(kCollectedHeaders) / sizeof(kCollectedHeaders[0]));

    for (auto& route : routes_) {
        RouteHandler h = route.handler;
        ::WebServer* srv = server_;

        server_->on(route.path.c_str(), parseHttpMethod(route.method), [srv, h]() {
            HttpRequest req = buildRequest(srv, true);
            HttpResponse resp = h(req);
            srv->send(resp.statusCode, resolveContentType(resp), resp.body.c_str());
        });
    }

    for (auto& route : uploadRoutes_) {
        RouteHandler fh = route.finishHandler;
        UploadHandler uh = route.uploadHandler;
        ::WebServer* srv = server_;

        server_->on(
            route.path.c_str(),
            parseHttpMethod(route.method),
            [srv, fh]() {
                HttpRequest req = buildRequest(srv, false);
                HttpResponse resp = fh(req);
                srv->sendHeader("Connection", "close");
                srv->client().setNoDelay(true);
                srv->send(resp.statusCode, resolveContentType(resp), resp.body.c_str());
            },
            [srv, uh]() {
                HTTPUpload& upload = srv->upload();
                UploadChunk chunk;
                chunk.filename = upload.filename.c_str();
                chunk.contentLength = parseUploadExpectedSize(srv);

                switch (upload.status) {
                    case UPLOAD_FILE_START:
                        chunk.phase = UploadPhase::START;
                        chunk.data = nullptr;
                        chunk.length = 0;
                        chunk.totalBytesReceived = 0;
                        break;
                    case UPLOAD_FILE_WRITE:
                        chunk.phase = UploadPhase::WRITE;
                        chunk.data = upload.buf;
                        chunk.length = upload.currentSize;
                        chunk.totalBytesReceived = upload.totalSize + upload.currentSize;
                        break;
                    case UPLOAD_FILE_END:
                        chunk.phase = UploadPhase::END;
                        chunk.data = nullptr;
                        chunk.length = 0;
                        chunk.totalBytesReceived = upload.totalSize;
                        break;
                    case UPLOAD_FILE_ABORTED:
                        chunk.phase = UploadPhase::ABORTED;
                        chunk.data = nullptr;
                        chunk.length = 0;
                        chunk.totalBytesReceived = upload.totalSize;
                        break;
                }

                uh(chunk);
                delay(0);
            }
        );
    }

    server_->begin();
}

void Esp32HttpServer::handleClient() {
    if (server_) {
        server_->handleClient();
    }
}

}  // namespace bindicator

// ABOUTME: Records registered routes and simulates incoming HTTP requests
// ABOUTME: Call simulateRequest() in tests to trigger route handlers
#pragma once

#include "src/platform/http_server.h"
#include <map>
#include <string>
#include <vector>

namespace bindicator {

class FakeHttpServer : public HttpServer {
public:
    struct Route {
        std::string method;
        RouteHandler handler;
    };
    struct UploadRoute {
        std::string method;
        RouteHandler finishHandler;
        UploadHandler uploadHandler;
    };
    std::map<std::string, Route> routes;
    std::map<std::string, UploadRoute> uploadRoutes;
    bool started = false;
    uint16_t port = 0;

    void on(const std::string& path, const std::string& method,
            RouteHandler handler) override {
        routes[method + " " + path] = {method, handler};
    }

    void onUpload(const std::string& path, const std::string& method,
                  RouteHandler finishHandler,
                  UploadHandler uploadHandler) override {
        uploadRoutes[method + " " + path] = {method, finishHandler, uploadHandler};
    }

    void handleClient() override {}

    void begin(uint16_t p = 80) override {
        started = true;
        port = p;
    }

    HttpResponse simulateUpload(const std::string& path,
                                const std::string& filename,
                                const std::vector<std::string>& chunks,
                                size_t expectedSize = 0,
                                bool aborted = false,
                                const std::string& method = "POST") {
        auto it = uploadRoutes.find(method + " " + path);
        if (it == uploadRoutes.end()) return {404, "Not found"};

        UploadChunk startChunk;
        startChunk.phase = UploadPhase::START;
        startChunk.filename = filename;
        startChunk.contentLength = expectedSize;
        it->second.uploadHandler(startChunk);

        size_t total = 0;
        for (const auto& c : chunks) {
            total += c.size();
            UploadChunk writeChunk;
            writeChunk.phase = UploadPhase::WRITE;
            writeChunk.filename = filename;
            writeChunk.data = reinterpret_cast<const uint8_t*>(c.data());
            writeChunk.length = c.size();
            writeChunk.totalBytesReceived = total;
            writeChunk.contentLength = expectedSize;
            it->second.uploadHandler(writeChunk);
        }

        UploadChunk endChunk;
        endChunk.phase = aborted ? UploadPhase::ABORTED : UploadPhase::END;
        endChunk.filename = filename;
        endChunk.totalBytesReceived = total;
        endChunk.contentLength = expectedSize;
        it->second.uploadHandler(endChunk);

        HttpRequest req;
        req.method = method;
        req.path = path;
        return it->second.finishHandler(req);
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
        if (it != routes.end()) {
            HttpRequest req;
            req.method = method;
            req.path = path;
            req.body = body;
            req.headers = headers;
            req.params = params;
            return it->second.handler(req);
        }

        auto upIt = uploadRoutes.find(method + " " + path);
        if (upIt != uploadRoutes.end()) {
            HttpRequest req;
            req.method = method;
            req.path = path;
            req.body = body;
            req.headers = headers;
            req.params = params;
            return upIt->second.finishHandler(req);
        }

        return {404, "Not found"};
    }
};

}  // namespace bindicator

// ABOUTME: Non-blocking localhost POSIX TCP HTTP server for the desktop simulator
// ABOUTME: Dispatches HTTP/1.1 requests to registered WebServer RouteHandlers
#include "sim_http_server.h"
#include "src/services/url_utils.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>

namespace bindicator {

SimHttpServer::SimHttpServer(Log& log, uint16_t defaultPort)
    : log_(log), defaultPort_(defaultPort), port_(defaultPort) {}

SimHttpServer::~SimHttpServer() {
    if (listenFd_ >= 0) {
        close(listenFd_);
        listenFd_ = -1;
    }
}

void SimHttpServer::on(const std::string& path, const std::string& method,
                        RouteHandler handler) {
    routes_.push_back({path, method, std::move(handler)});
}

void SimHttpServer::begin(uint16_t port) {
    // Port 80 requires root on macOS/Linux; map default port 80 to defaultPort_ (8080)
    port_ = (port == 80) ? defaultPort_ : port;

    if (listenFd_ >= 0) {
        close(listenFd_);
        listenFd_ = -1;
    }

    listenFd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd_ < 0) {
        log_.error("SimHttpServer", "Failed to create socket");
        return;
    }

    int opt = 1;
    setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port_);

    if (bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        log_.error("SimHttpServer",
                   ("Failed to bind localhost:" + std::to_string(port_)).c_str());
        close(listenFd_);
        listenFd_ = -1;
        return;
    }

    if (listen(listenFd_, 8) < 0) {
        log_.error("SimHttpServer", "Failed to listen on socket");
        close(listenFd_);
        listenFd_ = -1;
        return;
    }

    int flags = fcntl(listenFd_, F_GETFL, 0);
    fcntl(listenFd_, F_SETFL, flags | O_NONBLOCK);

    log_.info("SimHttpServer",
              ("Listening on http://127.0.0.1:" + std::to_string(port_) +
               " (" + std::to_string(routes_.size()) + " routes)").c_str());
}

void SimHttpServer::handleClient() {
    if (listenFd_ < 0) return;

    while (true) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(listenFd_, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientFd < 0) {
            break;  // EAGAIN / EWOULDBLOCK — no pending connections
        }
        serveClient(clientFd);
        close(clientFd);
    }
}

static std::string statusReason(int code) {
    switch (code) {
        case 200: return "OK";
        case 302: return "Found";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 500: return "Internal Server Error";
        default:  return "OK";
    }
}

void SimHttpServer::serveClient(int clientFd) {
    // Set short read timeout so a stalled client can't hang the main loop
    timeval tv{};
    tv.tv_sec = 0;
    tv.tv_usec = 200000;  // 200ms
    setsockopt(clientFd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    std::string raw;
    char buf[4096];
    size_t headerEnd = std::string::npos;
    size_t contentLength = 0;

    while (raw.size() < 65536) {
        ssize_t n = recv(clientFd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, static_cast<size_t>(n));

        if (headerEnd == std::string::npos) {
            headerEnd = raw.find("\r\n\r\n");
            if (headerEnd != std::string::npos) {
                std::string headersPart = raw.substr(0, headerEnd);
                std::istringstream hss(headersPart);
                std::string line;
                std::getline(hss, line);  // request line
                while (std::getline(hss, line)) {
                    auto colon = line.find(':');
                    if (colon != std::string::npos) {
                        std::string k = line.substr(0, colon);
                        std::transform(k.begin(), k.end(), k.begin(),
                                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                        if (k == "content-length") {
                            std::string v = line.substr(colon + 1);
                            contentLength = static_cast<size_t>(std::strtoul(v.c_str(), nullptr, 10));
                        }
                    }
                }
            }
        }
        if (headerEnd != std::string::npos &&
            raw.size() >= headerEnd + 4 + contentLength) {
            break;
        }
    }

    if (headerEnd == std::string::npos) return;

    HttpRequest req;
    std::string headersPart = raw.substr(0, headerEnd);
    req.body = raw.substr(headerEnd + 4, contentLength);

    std::istringstream iss(headersPart);
    std::string requestLine;
    if (!std::getline(iss, requestLine)) return;
    if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();

    std::string target;
    {
        std::istringstream rl(requestLine);
        rl >> req.method >> target;
    }

    auto qPos = target.find('?');
    if (qPos != std::string::npos) {
        req.path = target.substr(0, qPos);
        std::string query = target.substr(qPos + 1);
        size_t pos = 0;
        while (pos < query.size()) {
            size_t amp = query.find('&', pos);
            std::string pair = query.substr(pos, amp == std::string::npos ? std::string::npos : amp - pos);
            auto eq = pair.find('=');
            if (eq != std::string::npos) {
                req.params[url_utils::decode(pair.substr(0, eq))] =
                    url_utils::decode(pair.substr(eq + 1));
            }
            pos = (amp == std::string::npos) ? query.size() : amp + 1;
        }
    } else {
        req.path = target;
    }

    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::string val = line.substr(colon + 1);
            while (!val.empty() && val.front() == ' ') val.erase(val.begin());
            req.headers[key] = val;
        }
    }

    HttpResponse resp{404, R"({"error":"not found"})", "application/json"};
    for (const auto& route : routes_) {
        if (route.path == req.path && route.method == req.method) {
            resp = route.handler(req);
            break;
        }
    }

    std::string contentType = resp.contentType;
    if (contentType.empty()) {
        if (resp.body.find("<html") != std::string::npos ||
            resp.body.find("<!DOCTYPE") != std::string::npos) {
            contentType = "text/html; charset=utf-8";
        } else if (!resp.body.empty() && (resp.body[0] == '{' || resp.body[0] == '[')) {
            contentType = "application/json";
        } else {
            contentType = "text/plain";
        }
    }

    std::ostringstream out;
    out << "HTTP/1.1 " << resp.statusCode << " " << statusReason(resp.statusCode) << "\r\n"
        << "Content-Type: " << contentType << "\r\n"
        << "Content-Length: " << resp.body.size() << "\r\n"
        << "Connection: close\r\n\r\n"
        << resp.body;

    std::string responseStr = out.str();
    size_t sent = 0;
    while (sent < responseStr.size()) {
        ssize_t n = send(clientFd, responseStr.data() + sent, responseStr.size() - sent, 0);
        if (n <= 0) break;
        sent += static_cast<size_t>(n);
    }
}

}  // namespace bindicator

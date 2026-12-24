// ABOUTME: Non-blocking localhost POSIX TCP HTTP server for the desktop simulator
// ABOUTME: Dispatches HTTP/1.1 requests and multipart uploads to WebServer handlers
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

void SimHttpServer::onUpload(const std::string& path, const std::string& method,
                             RouteHandler finishHandler,
                             UploadHandler uploadHandler) {
    uploadRoutes_.push_back({path, method, std::move(finishHandler), std::move(uploadHandler)});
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
               " (" + std::to_string(routes_.size() + uploadRoutes_.size()) + " routes)").c_str());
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
        case 409: return "Conflict";
        case 500: return "Internal Server Error";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        default:  return "OK";
    }
}

static std::string toLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static std::string findHeaderInsensitive(const Headers& headers, const std::string& lowerName) {
    for (const auto& kv : headers) {
        if (toLowerCopy(kv.first) == lowerName) {
            return kv.second;
        }
    }
    return "";
}

static bool extractMultipartFile(const std::string& body,
                                 const std::string& contentType,
                                 std::string& filenameOut,
                                 std::string& payloadOut) {
    std::string lowerCt = toLowerCopy(contentType);
    auto bPos = lowerCt.find("boundary=");
    if (bPos == std::string::npos) {
        return false;
    }

    std::string boundary = contentType.substr(bPos + 9);
    auto semi = boundary.find(';');
    if (semi != std::string::npos) boundary = boundary.substr(0, semi);
    while (!boundary.empty() && (boundary.front() == ' ' || boundary.front() == '"')) {
        boundary.erase(boundary.begin());
    }
    while (!boundary.empty() && (boundary.back() == ' ' || boundary.back() == '"' || boundary.back() == '\r')) {
        boundary.pop_back();
    }
    if (boundary.empty()) return false;

    std::string delim = "--" + boundary;
    size_t partStart = body.find(delim);
    if (partStart == std::string::npos) return false;

    while (partStart != std::string::npos) {
        partStart += delim.size();
        if (partStart + 2 <= body.size() && body.compare(partStart, 2, "--") == 0) {
            break;  // End boundary
        }
        if (partStart + 2 <= body.size() && body.compare(partStart, 2, "\r\n") == 0) {
            partStart += 2;
        }
        size_t partHeaderEnd = body.find("\r\n\r\n", partStart);
        if (partHeaderEnd == std::string::npos) break;

        std::string partHeaders = body.substr(partStart, partHeaderEnd - partStart);
        size_t dataStart = partHeaderEnd + 4;
        size_t nextBoundary = body.find("\r\n" + delim, dataStart);
        if (nextBoundary == std::string::npos) break;

        auto fnPos = partHeaders.find("filename=\"");
        if (fnPos != std::string::npos) {
            size_t fnStart = fnPos + 10;
            size_t fnEnd = partHeaders.find('"', fnStart);
            if (fnEnd != std::string::npos) {
                filenameOut = partHeaders.substr(fnStart, fnEnd - fnStart);
            }
            payloadOut = body.substr(dataStart, nextBoundary - dataStart);
            return true;
        }

        partStart = nextBoundary + 2;
    }
    return false;
}

void SimHttpServer::serveClient(int clientFd) {
    // Short initial timeout while reading headers
    timeval tv{};
    tv.tv_sec = 0;
    tv.tv_usec = 200000;  // 200ms
    setsockopt(clientFd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    std::string raw;
    char buf[4096];
    size_t headerEnd = std::string::npos;
    size_t contentLength = 0;
    size_t maxTotalBytes = 65536;
    const UploadRoute* matchedUpload = nullptr;

    HttpRequest req;

    auto parseHeaders = [&](const std::string& headersPart) -> bool {
        std::istringstream iss(headersPart);
        std::string requestLine;
        if (!std::getline(iss, requestLine)) return false;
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
                if (toLowerCopy(key) == "content-length") {
                    contentLength = static_cast<size_t>(std::strtoul(val.c_str(), nullptr, 10));
                }
            }
        }

        for (const auto& route : uploadRoutes_) {
            if (route.path == req.path && route.method == req.method) {
                matchedUpload = &route;
                maxTotalBytes = 4u * 1024u * 1024u;  // 4 MB for simulated firmware uploads
                timeval uploadTv{};
                uploadTv.tv_sec = 5;
                uploadTv.tv_usec = 0;
                setsockopt(clientFd, SOL_SOCKET, SO_RCVTIMEO, &uploadTv, sizeof(uploadTv));
                break;
            }
        }
        return true;
    };

    while (raw.size() < maxTotalBytes) {
        ssize_t n = recv(clientFd, buf, sizeof(buf), 0);
        if (n <= 0) break;
        raw.append(buf, static_cast<size_t>(n));

        if (headerEnd == std::string::npos) {
            headerEnd = raw.find("\r\n\r\n");
            if (headerEnd != std::string::npos) {
                if (!parseHeaders(raw.substr(0, headerEnd))) return;
            }
        }
        if (headerEnd != std::string::npos &&
            raw.size() >= headerEnd + 4 + contentLength) {
            break;
        }
    }

    if (headerEnd == std::string::npos) return;

    std::string body = raw.substr(headerEnd + 4, contentLength);
    HttpResponse resp{404, R"({"error":"not found"})", "application/json"};

    if (matchedUpload) {
        std::string filename = "firmware.bin";
        std::string payload;
        std::string contentType = findHeaderInsensitive(req.headers, "content-type");
        bool hasMultipart = extractMultipartFile(body, contentType, filename, payload);
        bool truncated = (contentLength > 0 && raw.size() < headerEnd + 4 + contentLength);

        if (hasMultipart || (!body.empty() && toLowerCopy(contentType).find("multipart/form-data") == std::string::npos)) {
            if (!hasMultipart) {
                payload = body;
            }
            size_t expectedSize = payload.size();
            std::string fwSizeHdr = findHeaderInsensitive(req.headers, "x-firmware-size");
            if (!fwSizeHdr.empty()) {
                expectedSize = static_cast<size_t>(std::strtoul(fwSizeHdr.c_str(), nullptr, 10));
            }

            UploadChunk startChunk;
            startChunk.phase = UploadPhase::START;
            startChunk.filename = filename;
            startChunk.contentLength = expectedSize;
            matchedUpload->uploadHandler(startChunk);

            size_t offset = 0;
            const size_t kChunkSize = 4096;
            while (offset < payload.size()) {
                size_t len = std::min(kChunkSize, payload.size() - offset);
                UploadChunk writeChunk;
                writeChunk.phase = UploadPhase::WRITE;
                writeChunk.filename = filename;
                writeChunk.data = reinterpret_cast<const uint8_t*>(payload.data() + offset);
                writeChunk.length = len;
                writeChunk.totalBytesReceived = offset + len;
                writeChunk.contentLength = expectedSize;
                matchedUpload->uploadHandler(writeChunk);
                offset += len;
            }

            UploadChunk endChunk;
            endChunk.phase = truncated ? UploadPhase::ABORTED : UploadPhase::END;
            endChunk.filename = filename;
            endChunk.totalBytesReceived = offset;
            endChunk.contentLength = expectedSize;
            matchedUpload->uploadHandler(endChunk);
        }

        resp = matchedUpload->finishHandler(req);
    } else {
        req.body = body;
        for (const auto& route : routes_) {
            if (route.path == req.path && route.method == req.method) {
                resp = route.handler(req);
                break;
            }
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

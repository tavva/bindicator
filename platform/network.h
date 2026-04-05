// ABOUTME: Abstract interface for WiFi connectivity and HTTP client
// ABOUTME: Transient HTTP failures are retried inside the implementation
#pragma once

#include <string>
#include <map>

struct HttpResponse {
    int statusCode;
    std::string body;
};

using Headers = std::map<std::string, std::string>;

class Network {
public:
    virtual bool connect(const std::string& ssid, const std::string& password) = 0;
    virtual bool isConnected() = 0;
    virtual void startAP(const std::string& name) = 0;
    virtual void stopAP() = 0;
    virtual void startMDNS(const std::string& hostname) = 0;
    virtual void stopMDNS() = 0;

    virtual HttpResponse get(const std::string& url, const Headers& headers = {}) = 0;
    virtual HttpResponse post(const std::string& url, const std::string& body,
                              const Headers& headers = {}) = 0;

    virtual ~Network() = default;
};

// ABOUTME: ESP32 network implementation wrapping WiFi, ESPmDNS, and HTTPClient
// ABOUTME: Provides WiFi station/AP mode, mDNS, and HTTP client with timeouts & retries
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_NETWORK_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_NETWORK_H

#include <WiFi.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include "src/platform/network.h"

namespace bindicator {

class Esp32Network : public Network {
public:
    bool connect(const std::string& ssid, const std::string& password) override;
    bool isConnected() override;
    void startAP(const std::string& name) override;
    void stopAP() override;
    void startMDNS(const std::string& hostname) override;
    void stopMDNS() override;
    std::string getLocalIp() override;

    HttpResponse get(const std::string& url, const Headers& headers = {}) override;
    HttpResponse post(const std::string& url, const std::string& body,
                      const Headers& headers = {}) override;

private:
    static const int WIFI_CONNECT_TIMEOUT_MS = 10000;
    static const int WIFI_CONNECT_POLL_MS = 500;
    static const int HTTP_TIMEOUT_MS = 10000;
    static const int HTTP_MAX_ATTEMPTS = 3;

    void applyHeaders(HTTPClient& http, const Headers& headers);
    HttpResponse performRequest(const std::string& method, const std::string& url,
                                const std::string& body, const Headers& headers);
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_NETWORK_H

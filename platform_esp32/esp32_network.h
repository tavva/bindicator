// ABOUTME: ESP32 network implementation wrapping WiFi, ESPmDNS, and HTTPClient
// ABOUTME: Provides WiFi station/AP mode, mDNS, and HTTP client for API calls
#pragma once

#include <WiFi.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include "platform/network.h"

class Esp32Network : public Network {
public:
    bool connect(const std::string& ssid, const std::string& password) override;
    bool isConnected() override;
    void startAP(const std::string& name) override;
    void stopAP() override;
    void startMDNS(const std::string& hostname) override;
    void stopMDNS() override;

    HttpResponse get(const std::string& url, const Headers& headers = {}) override;
    HttpResponse post(const std::string& url, const std::string& body,
                      const Headers& headers = {}) override;

private:
    static const int WIFI_CONNECT_TIMEOUT_MS = 10000;
    static const int WIFI_CONNECT_POLL_MS = 500;

    void applyHeaders(HTTPClient& http, const Headers& headers);
};

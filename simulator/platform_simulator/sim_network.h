// ABOUTME: Simulator network using libcurl for HTTP and no-op WiFi
// ABOUTME: WiFi connect/isConnected always succeed; AP/mDNS log but do nothing
#pragma once

#include "platform/network.h"
#include "platform/log.h"

class SimNetwork : public Network {
public:
    explicit SimNetwork(Log& log);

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
    Log& log_;
    bool connected_ = false;

    HttpResponse curlRequest(const std::string& method,
                             const std::string& url,
                             const std::string& body,
                             const Headers& headers);
};

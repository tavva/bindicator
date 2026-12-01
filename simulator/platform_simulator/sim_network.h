// ABOUTME: Simulator network using libcurl for HTTP and no-op WiFi
// ABOUTME: Tracks simulated WiFi connection state and localhost IP
#pragma once

#include "src/platform/network.h"
#include "src/platform/log.h"

namespace bindicator {

class SimNetwork : public Network {
public:
    explicit SimNetwork(Log& log, std::string localHost = "127.0.0.1:8080");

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
    Log& log_;
    std::string localHost_;
    bool connected_ = false;

    HttpResponse curlRequest(const std::string& method,
                             const std::string& url,
                             const std::string& body,
                             const Headers& headers);
};

}  // namespace bindicator

// ABOUTME: Preconfigured HTTP responses and WiFi state for testing
// ABOUTME: Records all requests made for assertion
#pragma once

#include "src/platform/network.h"
#include <vector>
#include <queue>

namespace bindicator {

struct RecordedRequest {
    std::string method;  // "GET" or "POST"
    std::string url;
    std::string body;
    Headers headers;
};

class FakeNetwork : public Network {
public:
    bool connected = false;
    bool connectShouldSucceed = true;
    int connectCalls = 0;
    bool apActive = false;
    std::string apName;
    std::string mdnsHostname;
    std::string localIp = "192.168.1.50";
    std::vector<RecordedRequest> requests;
    std::queue<HttpResponse> getResponses;
    std::queue<HttpResponse> postResponses;

    bool connect(const std::string& ssid, const std::string& password) override {
        (void)ssid;
        (void)password;
        connectCalls++;
        connected = connectShouldSucceed;
        return connectShouldSucceed;
    }
    bool isConnected() override { return connected; }
    void startAP(const std::string& name) override { apActive = true; apName = name; }
    void stopAP() override { apActive = false; apName.clear(); }
    void startMDNS(const std::string& hostname) override { mdnsHostname = hostname; }
    void stopMDNS() override { mdnsHostname.clear(); }
    std::string getLocalIp() override { return connected ? localIp : "192.168.4.1"; }

    HttpResponse get(const std::string& url, const Headers& headers = {}) override {
        requests.push_back({"GET", url, "", headers});
        if (!getResponses.empty()) {
            auto r = getResponses.front();
            getResponses.pop();
            return r;
        }
        return {500, "No fake response configured"};
    }

    HttpResponse post(const std::string& url, const std::string& body,
                      const Headers& headers = {}) override {
        requests.push_back({"POST", url, body, headers});
        if (!postResponses.empty()) {
            auto r = postResponses.front();
            postResponses.pop();
            return r;
        }
        return {500, "No fake response configured"};
    }

    void enqueueGet(int status, const std::string& body) {
        getResponses.push({status, body});
    }
    void enqueuePost(int status, const std::string& body) {
        postResponses.push({status, body});
    }
};

}  // namespace bindicator

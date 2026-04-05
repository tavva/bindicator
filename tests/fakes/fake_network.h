// ABOUTME: Preconfigured HTTP responses and WiFi state for testing
// ABOUTME: Records all requests made for assertion
#pragma once

#include "platform/network.h"
#include <vector>
#include <queue>

struct RecordedRequest {
    std::string method;  // "GET" or "POST"
    std::string url;
    std::string body;
    Headers headers;
};

class FakeNetwork : public Network {
public:
    bool connected = false;
    bool apActive = false;
    std::string apName;
    std::string mdnsHostname;
    std::vector<RecordedRequest> requests;
    std::queue<HttpResponse> getResponses;
    std::queue<HttpResponse> postResponses;

    bool connect(const std::string& ssid, const std::string& password) override {
        connected = true;
        return true;
    }
    bool isConnected() override { return connected; }
    void startAP(const std::string& name) override { apActive = true; apName = name; }
    void stopAP() override { apActive = false; apName.clear(); }
    void startMDNS(const std::string& hostname) override { mdnsHostname = hostname; }
    void stopMDNS() override { mdnsHostname.clear(); }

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

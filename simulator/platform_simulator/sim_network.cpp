// ABOUTME: Simulator HTTP via libcurl; WiFi operations are stubs
// ABOUTME: All HTTP errors are surfaced in the returned HttpResponse
#include "sim_network.h"
#include <curl/curl.h>
#include <cstring>

namespace bindicator {

static size_t writeCallback(void* contents, size_t size, size_t nmemb,
                            std::string* out) {
    size_t total = size * nmemb;
    out->append(static_cast<char*>(contents), total);
    return total;
}

SimNetwork::SimNetwork(Log& log, std::string localHost)
    : log_(log), localHost_(std::move(localHost)) {}

bool SimNetwork::connect(const std::string& ssid, const std::string& password) {
    (void)password;
    log_.info("SimNetwork", ("WiFi connect: " + ssid).c_str());
    connected_ = true;
    return true;
}

bool SimNetwork::isConnected() {
    return connected_;
}

void SimNetwork::startAP(const std::string& name) {
    log_.info("SimNetwork", ("startAP (no-op): " + name).c_str());
}

void SimNetwork::stopAP() {
    log_.info("SimNetwork", "stopAP (no-op)");
}

void SimNetwork::startMDNS(const std::string& hostname) {
    log_.info("SimNetwork", ("startMDNS (no-op): " + hostname).c_str());
}

void SimNetwork::stopMDNS() {
    log_.info("SimNetwork", "stopMDNS (no-op)");
}

std::string SimNetwork::getLocalIp() {
    return localHost_;
}

HttpResponse SimNetwork::get(const std::string& url, const Headers& headers) {
    return curlRequest("GET", url, "", headers);
}

HttpResponse SimNetwork::post(const std::string& url, const std::string& body,
                               const Headers& headers) {
    return curlRequest("POST", url, body, headers);
}

HttpResponse SimNetwork::curlRequest(const std::string& method,
                                      const std::string& url,
                                      const std::string& body,
                                      const Headers& headers) {
    HttpResponse response{0, ""};

    CURL* curl = curl_easy_init();
    if (!curl) {
        log_.error("SimNetwork", "curl_easy_init failed");
        return response;
    }

    std::string responseBody;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseBody);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    struct curl_slist* headerList = nullptr;
    for (const auto& pair : headers) {
        std::string h = pair.first + ": " + pair.second;
        headerList = curl_slist_append(headerList, h.c_str());
    }
    if (headerList) {
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headerList);
    }

    if (method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    }

    CURLcode res = curl_easy_perform(curl);
    if (res == CURLE_OK) {
        long httpCode = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
        response.statusCode = static_cast<int>(httpCode);
        response.body = responseBody;
    } else {
        log_.error("SimNetwork", curl_easy_strerror(res));
    }

    if (headerList) curl_slist_free_all(headerList);
    curl_easy_cleanup(curl);
    return response;
}

}  // namespace bindicator

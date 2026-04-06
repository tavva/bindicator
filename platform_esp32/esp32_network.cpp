// ABOUTME: ESP32 WiFi, mDNS, and HTTP client implementation
// ABOUTME: Ported from oauth_handler and calendar_handler HTTP patterns
#include "platform_esp32/esp32_network.h"

bool Esp32Network::connect(const std::string& ssid, const std::string& password) {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("bindicator");
    WiFi.begin(ssid.c_str(), password.c_str());

    int elapsed = 0;
    while (WiFi.status() != WL_CONNECTED && elapsed < WIFI_CONNECT_TIMEOUT_MS) {
        delay(WIFI_CONNECT_POLL_MS);
        elapsed += WIFI_CONNECT_POLL_MS;
    }

    return WiFi.status() == WL_CONNECTED;
}

bool Esp32Network::isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

void Esp32Network::startAP(const std::string& name) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(name.c_str());
}

void Esp32Network::stopAP() {
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
}

void Esp32Network::startMDNS(const std::string& hostname) {
    MDNS.begin(hostname.c_str());
    MDNS.addService("http", "tcp", 80);
}

void Esp32Network::stopMDNS() {
    MDNS.end();
}

HttpResponse Esp32Network::get(const std::string& url, const Headers& headers) {
    HTTPClient http;
    http.begin(url.c_str());
    applyHeaders(http, headers);

    int code = http.GET();
    HttpResponse response;
    response.statusCode = code;
    if (code > 0) {
        response.body = http.getString().c_str();
    }
    http.end();
    return response;
}

HttpResponse Esp32Network::post(const std::string& url, const std::string& body,
                                 const Headers& headers) {
    HTTPClient http;
    http.begin(url.c_str());
    applyHeaders(http, headers);

    int code = http.POST(String(body.c_str()));
    HttpResponse response;
    response.statusCode = code;
    if (code > 0) {
        response.body = http.getString().c_str();
    }
    http.end();
    return response;
}

void Esp32Network::applyHeaders(HTTPClient& http, const Headers& headers) {
    for (const auto& pair : headers) {
        http.addHeader(String(pair.first.c_str()), String(pair.second.c_str()));
    }
}

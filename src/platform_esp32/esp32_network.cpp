// ABOUTME: ESP32 WiFi, mDNS, and HTTP client implementation
// ABOUTME: Preserves AP mode when connecting during setup and retries transient HTTP errors
#include "src/platform_esp32/esp32_network.h"

namespace bindicator {

bool Esp32Network::connect(const std::string& ssid, const std::string& password) {
    WiFiMode_t currentMode = WiFi.getMode();
    if (currentMode == WIFI_AP || currentMode == WIFI_AP_STA) {
        WiFi.mode(WIFI_AP_STA);
    } else {
        WiFi.mode(WIFI_STA);
    }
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

std::string Esp32Network::getLocalIp() {
    if (WiFi.status() == WL_CONNECTED) {
        return std::string(WiFi.localIP().toString().c_str());
    }
    return std::string(WiFi.softAPIP().toString().c_str());
}

HttpResponse Esp32Network::get(const std::string& url, const Headers& headers) {
    return performRequest("GET", url, "", headers);
}

HttpResponse Esp32Network::post(const std::string& url, const std::string& body,
                                 const Headers& headers) {
    return performRequest("POST", url, body, headers);
}

HttpResponse Esp32Network::performRequest(const std::string& method,
                                          const std::string& url,
                                          const std::string& body,
                                          const Headers& headers) {
    HttpResponse response;

    for (int attempt = 0; attempt < HTTP_MAX_ATTEMPTS; attempt++) {
        HTTPClient http;
        http.setConnectTimeout(HTTP_TIMEOUT_MS);
        http.setTimeout(HTTP_TIMEOUT_MS);
        http.begin(url.c_str());
        applyHeaders(http, headers);

        int code = (method == "POST")
            ? http.POST(String(body.c_str()))
            : http.GET();

        response.statusCode = code;
        response.body.clear();
        if (code > 0) {
            response.body = http.getString().c_str();
        }
        http.end();

        // Retry only on transport failures (code <= 0) or 5xx server errors
        if (code > 0 && code < 500) {
            return response;
        }
        if (attempt < HTTP_MAX_ATTEMPTS - 1) {
            delay(500 * (attempt + 1));
        }
    }

    return response;
}

void Esp32Network::applyHeaders(HTTPClient& http, const Headers& headers) {
    for (const auto& pair : headers) {
        http.addHeader(String(pair.first.c_str()), String(pair.second.c_str()));
    }
}

}  // namespace bindicator

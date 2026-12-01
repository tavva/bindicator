// ABOUTME: Manages Google OAuth2 token lifecycle
// ABOUTME: Handles token refresh, caching, auth code exchange, and storage
#pragma once
#ifndef BINDICATOR_SRC_SERVICES_AUTH_SERVICE_H
#define BINDICATOR_SRC_SERVICES_AUTH_SERVICE_H

#include "src/platform/network.h"
#include "src/platform/storage.h"
#include "src/platform/clock.h"
#include "src/platform/log.h"
#include <mutex>
#include <string>

namespace bindicator {

class AuthService {
public:
    AuthService(Network& network, Storage& storage, Clock& clock, Log& log,
                const std::string& clientId, const std::string& clientSecret,
                const std::string& redirectUri);

    std::string getAccessToken();
    void invalidateAccessToken();
    std::string startAuthFlow(const std::string& deviceHost);
    bool handleCallback(const std::string& code);
    bool isAuthorised() const;

    // Storage keys (all <= 15 chars for ESP32 NVS compatibility)
    static const char* KEY_ACCESS_TOKEN;
    static const char* KEY_TOKEN_EXPIRY;
    static const char* KEY_REFRESH_TOKEN;

private:
    Network& network_;
    Storage& storage_;
    Clock& clock_;
    Log& log_;
    std::string clientId_;
    std::string clientSecret_;
    std::string redirectUri_;
    mutable std::mutex mutex_;

    bool refreshAccessTokenLocked();

    static const time_t EXPIRY_SAFETY_BUFFER_SECONDS = 60;
    static const char* TOKEN_ENDPOINT;
    static const char* AUTH_ENDPOINT;
    static const char* SCOPE;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_SERVICES_AUTH_SERVICE_H

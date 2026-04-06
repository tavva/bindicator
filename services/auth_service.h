// ABOUTME: Manages Google OAuth2 token lifecycle
// ABOUTME: Handles token refresh, caching, auth code exchange, and storage
#pragma once

#include "platform/network.h"
#include "platform/storage.h"
#include "platform/clock.h"
#include "platform/log.h"
#include <string>

class AuthService {
public:
    AuthService(Network& network, Storage& storage, Clock& clock, Log& log,
                const std::string& clientId, const std::string& clientSecret,
                const std::string& redirectUri);

    std::string getAccessToken();
    std::string startAuthFlow(const std::string& deviceIp);
    bool handleCallback(const std::string& code);
    bool isAuthorised() const;

private:
    Network& network_;
    Storage& storage_;
    Clock& clock_;
    std::string clientId_;
    std::string clientSecret_;
    std::string redirectUri_;

    bool refreshAccessToken();

    static const char* KEY_ACCESS_TOKEN;
    static const char* KEY_TOKEN_EXPIRY;
    static const char* KEY_REFRESH_TOKEN;

    static const char* TOKEN_ENDPOINT;
    static const char* AUTH_ENDPOINT;
    static const char* SCOPE;
};

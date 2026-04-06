// ABOUTME: OAuth2 implementation — exchanges codes, refreshes tokens, caches results
// ABOUTME: All HTTP goes through the Network abstraction
#include "auth_service.h"
#include <sstream>
#include <iomanip>
#include <cctype>

const char* AuthService::TOKEN_ENDPOINT = "https://oauth2.googleapis.com/token";
const char* AuthService::AUTH_ENDPOINT = "https://accounts.google.com/o/oauth2/v2/auth";
const char* AuthService::SCOPE = "https://www.googleapis.com/auth/calendar.readonly";

AuthService::AuthService(Network& network, Storage& storage, Clock& clock,
                         Log& log, const std::string& clientId,
                         const std::string& clientSecret,
                         const std::string& redirectUri)
    : network_(network), storage_(storage), clock_(clock),
      clientId_(clientId), clientSecret_(clientSecret), redirectUri_(redirectUri) {
    (void)log;
}

const char* AuthService::KEY_ACCESS_TOKEN = "oauth_access_token";
const char* AuthService::KEY_TOKEN_EXPIRY = "oauth_token_expiry";
const char* AuthService::KEY_REFRESH_TOKEN = "oauth_refresh_token";

bool AuthService::isAuthorised() const {
    return !storage_.getString(KEY_REFRESH_TOKEN).empty();
}

std::string AuthService::getAccessToken() {
    if (!isAuthorised()) return "";

    // Check persisted token first
    std::string cached = storage_.getString(KEY_ACCESS_TOKEN);
    std::string expiryStr = storage_.getString(KEY_TOKEN_EXPIRY, "0");
    time_t expiry = std::stol(expiryStr);
    if (!cached.empty() && clock_.now() < expiry) {
        return cached;
    }

    if (refreshAccessToken()) {
        return storage_.getString(KEY_ACCESS_TOKEN);
    }
    return "";
}

bool AuthService::refreshAccessToken() {
    std::string refreshToken = storage_.getString(KEY_REFRESH_TOKEN);
    if (refreshToken.empty()) return false;

    std::string body = "client_id=" + clientId_ +
                       "&client_secret=" + clientSecret_ +
                       "&refresh_token=" + refreshToken +
                       "&grant_type=refresh_token";

    Headers headers = {{"Content-Type", "application/x-www-form-urlencoded"}};
    HttpResponse resp = network_.post(TOKEN_ENDPOINT, body, headers);

    if (resp.statusCode != 200) return false;

    // Minimal JSON extraction
    auto extractString = [&](const std::string& key) -> std::string {
        std::string needle = "\"" + key + "\":\"";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return "";
        start += needle.length();
        size_t end = resp.body.find("\"", start);
        return resp.body.substr(start, end - start);
    };
    auto extractInt = [&](const std::string& key) -> int {
        std::string needle = "\"" + key + "\":";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return 0;
        start += needle.length();
        return std::stoi(resp.body.substr(start));
    };

    std::string accessToken = extractString("access_token");
    int expiresIn = extractInt("expires_in");
    time_t expiry = clock_.now() + expiresIn;

    storage_.putString(KEY_ACCESS_TOKEN, accessToken);
    storage_.putString(KEY_TOKEN_EXPIRY, std::to_string(expiry));

    return !accessToken.empty();
}

bool AuthService::handleCallback(const std::string& code) {
    std::string body = "code=" + code +
                       "&client_id=" + clientId_ +
                       "&client_secret=" + clientSecret_ +
                       "&redirect_uri=" + redirectUri_ +
                       "&grant_type=authorization_code";

    Headers headers = {{"Content-Type", "application/x-www-form-urlencoded"}};
    HttpResponse resp = network_.post(TOKEN_ENDPOINT, body, headers);

    if (resp.statusCode != 200) return false;

    auto extractString = [&](const std::string& key) -> std::string {
        std::string needle = "\"" + key + "\":\"";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return "";
        start += needle.length();
        size_t end = resp.body.find("\"", start);
        return resp.body.substr(start, end - start);
    };
    auto extractInt = [&](const std::string& key) -> int {
        std::string needle = "\"" + key + "\":";
        size_t start = resp.body.find(needle);
        if (start == std::string::npos) return 0;
        start += needle.length();
        return std::stoi(resp.body.substr(start));
    };

    std::string refreshToken = extractString("refresh_token");
    std::string accessToken = extractString("access_token");
    int expiresIn = extractInt("expires_in");
    time_t expiry = clock_.now() + expiresIn;

    if (!refreshToken.empty()) {
        storage_.putString(KEY_REFRESH_TOKEN, refreshToken);
    }
    if (!accessToken.empty()) {
        storage_.putString(KEY_ACCESS_TOKEN, accessToken);
        storage_.putString(KEY_TOKEN_EXPIRY, std::to_string(expiry));
    }

    return !refreshToken.empty() && !accessToken.empty();
}

// URL-encode a string for use in query parameters
static std::string urlEncode(const std::string& value) {
    std::ostringstream encoded;
    encoded.fill('0');
    encoded << std::hex;
    for (char c : value) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            encoded << c;
        } else {
            encoded << '%' << std::setw(2) << std::uppercase << (int)(unsigned char)c;
        }
    }
    return encoded.str();
}

std::string AuthService::startAuthFlow(const std::string& deviceIp) {
    // The cloud function expects a state param with device_ip and callback_path.
    // It redirects the browser back to http://<device_ip>/oauth_callback?code=...
    std::string state = "device_ip=" + deviceIp + "&callback_path=/oauth_callback";
    return std::string(AUTH_ENDPOINT) +
           "?client_id=" + urlEncode(clientId_) +
           "&redirect_uri=" + urlEncode(redirectUri_) +
           "&response_type=code" +
           "&scope=" + urlEncode(SCOPE) +
           "&access_type=offline" +
           "&prompt=consent" +
           "&state=" + urlEncode(state);
}

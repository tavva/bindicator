// ABOUTME: OAuth2 implementation — exchanges codes, refreshes tokens, caches results
// ABOUTME: Parses Google token JSON via ArduinoJson and URL-encodes all form bodies
#include "src/services/auth_service.h"
#include "src/services/url_utils.h"
#include <ArduinoJson.h>
#include <cstdlib>

namespace bindicator {

const char* AuthService::TOKEN_ENDPOINT = "https://oauth2.googleapis.com/token";
const char* AuthService::AUTH_ENDPOINT = "https://accounts.google.com/o/oauth2/v2/auth";
const char* AuthService::SCOPE = "https://www.googleapis.com/auth/calendar.readonly";

const char* AuthService::KEY_ACCESS_TOKEN = "oauth_access";
const char* AuthService::KEY_TOKEN_EXPIRY = "oauth_expiry";
const char* AuthService::KEY_REFRESH_TOKEN = "oauth_refresh";

static time_t parseEpoch(const std::string& str) {
    if (str.empty()) return 0;
    char* end = nullptr;
    long long val = std::strtoll(str.c_str(), &end, 10);
    if (end == str.c_str() || *end != '\0') return 0;
    return static_cast<time_t>(val);
}

AuthService::AuthService(Network& network, Storage& storage, Clock& clock,
                         Log& log, const std::string& clientId,
                         const std::string& clientSecret,
                         const std::string& redirectUri)
    : network_(network), storage_(storage), clock_(clock), log_(log),
      clientId_(clientId), clientSecret_(clientSecret), redirectUri_(redirectUri) {}

bool AuthService::isAuthorised() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return !storage_.getString(KEY_REFRESH_TOKEN).empty();
}

std::string AuthService::getAccessToken() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (storage_.getString(KEY_REFRESH_TOKEN).empty()) return "";

    std::string cached = storage_.getString(KEY_ACCESS_TOKEN);
    time_t expiry = parseEpoch(storage_.getString(KEY_TOKEN_EXPIRY, "0"));
    if (!cached.empty() && (clock_.now() + EXPIRY_SAFETY_BUFFER_SECONDS) < expiry) {
        return cached;
    }

    if (refreshAccessTokenLocked()) {
        return storage_.getString(KEY_ACCESS_TOKEN);
    }
    return "";
}

void AuthService::invalidateAccessToken() {
    std::lock_guard<std::mutex> lock(mutex_);
    storage_.remove(KEY_ACCESS_TOKEN);
    storage_.remove(KEY_TOKEN_EXPIRY);
}

bool AuthService::refreshAccessTokenLocked() {
    std::string refreshToken = storage_.getString(KEY_REFRESH_TOKEN);
    if (refreshToken.empty()) return false;

    std::string body = "client_id=" + url_utils::encode(clientId_) +
                       "&client_secret=" + url_utils::encode(clientSecret_) +
                       "&refresh_token=" + url_utils::encode(refreshToken) +
                       "&grant_type=refresh_token";

    Headers headers = {{"Content-Type", "application/x-www-form-urlencoded"}};
    HttpResponse resp = network_.post(TOKEN_ENDPOINT, body, headers);

    if (resp.statusCode != 200) {
        log_.error("auth", "Token refresh failed");
        return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, resp.body)) {
        log_.error("auth", "Failed to parse token refresh JSON");
        return false;
    }

    std::string accessToken = doc["access_token"] | "";
    int expiresIn = doc["expires_in"] | 0;
    if (accessToken.empty()) return false;

    time_t expiry = clock_.now() + expiresIn;
    storage_.putString(KEY_ACCESS_TOKEN, accessToken);
    storage_.putString(KEY_TOKEN_EXPIRY, std::to_string(static_cast<long long>(expiry)));
    return true;
}

bool AuthService::handleCallback(const std::string& code) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string body = "code=" + url_utils::encode(code) +
                       "&client_id=" + url_utils::encode(clientId_) +
                       "&client_secret=" + url_utils::encode(clientSecret_) +
                       "&redirect_uri=" + url_utils::encode(redirectUri_) +
                       "&grant_type=authorization_code";

    Headers headers = {{"Content-Type", "application/x-www-form-urlencoded"}};
    HttpResponse resp = network_.post(TOKEN_ENDPOINT, body, headers);

    if (resp.statusCode != 200) {
        log_.error("auth", "OAuth code exchange failed");
        return false;
    }

    JsonDocument doc;
    if (deserializeJson(doc, resp.body)) {
        log_.error("auth", "Failed to parse OAuth callback JSON");
        return false;
    }

    std::string refreshToken = doc["refresh_token"] | "";
    std::string accessToken = doc["access_token"] | "";
    int expiresIn = doc["expires_in"] | 0;
    time_t expiry = clock_.now() + expiresIn;

    if (!refreshToken.empty()) {
        storage_.putString(KEY_REFRESH_TOKEN, refreshToken);
    }
    if (!accessToken.empty()) {
        storage_.putString(KEY_ACCESS_TOKEN, accessToken);
        storage_.putString(KEY_TOKEN_EXPIRY, std::to_string(static_cast<long long>(expiry)));
    }

    return !storage_.getString(KEY_REFRESH_TOKEN).empty() && !accessToken.empty();
}

std::string AuthService::startAuthFlow(const std::string& deviceHost) {
    // The cloud function expects a state param with device_ip and callback_path.
    // It redirects the browser back to http://<device_ip>/oauth_callback?code=...
    std::string state = "device_ip=" + deviceHost + "&callback_path=/oauth_callback";
    return std::string(AUTH_ENDPOINT) +
           "?client_id=" + url_utils::encode(clientId_) +
           "&redirect_uri=" + url_utils::encode(redirectUri_) +
           "&response_type=code" +
           "&scope=" + url_utils::encode(SCOPE) +
           "&access_type=offline" +
           "&prompt=consent" +
           "&state=" + url_utils::encode(state);
}

}  // namespace bindicator

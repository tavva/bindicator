// ABOUTME: Tests for AuthService — OAuth2 token lifecycle
// ABOUTME: Covers token refresh, expiry, auth flow, and missing credentials
#include <gtest/gtest.h>
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "services/auth_service.h"

class AuthServiceTest : public ::testing::Test {
protected:
    FakeNetwork network;
    FakeStorage storage;
    FakeClock clock;
    FakeLog log;
    AuthService auth{network, storage, clock, log, "client_id", "client_secret", "https://redirect"};
};

TEST_F(AuthServiceTest, NotAuthorisedWhenNoRefreshToken) {
    EXPECT_FALSE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, AuthorisedWhenRefreshTokenExists) {
    storage.putString("oauth_refresh_token", "tok123");
    EXPECT_TRUE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, GetAccessTokenReturnsEmptyWhenNotAuthorised) {
    EXPECT_EQ(auth.getAccessToken(), "");
}

TEST_F(AuthServiceTest, GetAccessTokenRefreshesWhenExpired) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    network.enqueuePost(200,
        R"({"access_token":"new_access","expires_in":3600})");

    std::string token = auth.getAccessToken();
    EXPECT_EQ(token, "new_access");
    EXPECT_EQ(network.requests.size(), 1u);
    EXPECT_EQ(network.requests[0].method, "POST");
}

TEST_F(AuthServiceTest, GetAccessTokenReturnsCachedWhenValid) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200,
        R"({"access_token":"cached","expires_in":3600})");

    auth.getAccessToken();  // first call refreshes
    clock.utcTime = 2000;   // still within 3600s expiry
    std::string token = auth.getAccessToken();  // second call uses cache
    EXPECT_EQ(token, "cached");
    EXPECT_EQ(network.requests.size(), 1u);  // only one HTTP call
}

TEST_F(AuthServiceTest, GetAccessTokenRefreshesWhenCacheExpires) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200, R"({"access_token":"first","expires_in":3600})");
    network.enqueuePost(200, R"({"access_token":"second","expires_in":3600})");

    auth.getAccessToken();
    clock.utcTime = 5000;  // past 1000 + 3600 = 4600 expiry
    std::string token = auth.getAccessToken();
    EXPECT_EQ(token, "second");
    EXPECT_EQ(network.requests.size(), 2u);
}

TEST_F(AuthServiceTest, PersistsTokensToStorage) {
    storage.putString("oauth_refresh_token", "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200,
        R"({"access_token":"persisted","expires_in":3600})");

    auth.getAccessToken();
    EXPECT_EQ(storage.getString("oauth_access_token"), "persisted");
    EXPECT_EQ(storage.getString("oauth_token_expiry"), "4600");
}

TEST_F(AuthServiceTest, HandleCallbackStoresRefreshToken) {
    network.enqueuePost(200,
        R"({"access_token":"at","refresh_token":"rt","expires_in":3600})");

    bool ok = auth.handleCallback("auth_code_123");
    EXPECT_TRUE(ok);
    EXPECT_EQ(storage.getString("oauth_refresh_token"), "rt");
    EXPECT_TRUE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, HandleCallbackReturnsFalseOnError) {
    network.enqueuePost(400, R"({"error":"invalid_grant"})");

    bool ok = auth.handleCallback("bad_code");
    EXPECT_FALSE(ok);
    EXPECT_FALSE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, StartAuthFlowReturnsUrlWithEncodedState) {
    std::string url = auth.startAuthFlow("192.168.4.1");
    EXPECT_NE(url.find("client_id="), std::string::npos);
    // state param should be URL-encoded (& becomes %26, = becomes %3D, / becomes %2F)
    EXPECT_NE(url.find("state=device_ip"), std::string::npos);
    EXPECT_NE(url.find("callback_path"), std::string::npos);
    // Verify the whole thing is URL-encoded (no raw & inside state value)
    auto statePos = url.find("state=");
    auto nextParam = url.find("&", statePos);
    std::string stateValue = url.substr(statePos + 6,
        nextParam == std::string::npos ? std::string::npos : nextParam - statePos - 6);
    // The encoded state should not contain raw '&' or '/'
    EXPECT_EQ(stateValue.find("&"), std::string::npos);
    EXPECT_EQ(stateValue.find("/"), std::string::npos);
}

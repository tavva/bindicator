// ABOUTME: Tests for AuthService — OAuth2 token lifecycle
// ABOUTME: Covers pretty-printed JSON, safety margin, 401 invalidation, URL encoding
#include <gtest/gtest.h>
#include <cstring>
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "src/services/auth_service.h"

using namespace bindicator;

class AuthServiceTest : public ::testing::Test {
protected:
    FakeNetwork network;
    FakeStorage storage;
    FakeClock clock;
    FakeLog log;
    AuthService auth{network, storage, clock, log, "client_id", "secret+1/2=", "https://redirect.example/cb"};
};

TEST_F(AuthServiceTest, AllNvsKeysFitWithin15Chars) {
    EXPECT_LE(std::strlen(AuthService::KEY_ACCESS_TOKEN), 15u);
    EXPECT_LE(std::strlen(AuthService::KEY_TOKEN_EXPIRY), 15u);
    EXPECT_LE(std::strlen(AuthService::KEY_REFRESH_TOKEN), 15u);
}

TEST_F(AuthServiceTest, NotAuthorisedWhenNoRefreshToken) {
    EXPECT_FALSE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, AuthorisedWhenRefreshTokenExists) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "tok123");
    EXPECT_TRUE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, GetAccessTokenReturnsEmptyWhenNotAuthorised) {
    EXPECT_EQ(auth.getAccessToken(), "");
}

TEST_F(AuthServiceTest, GetAccessTokenParsesPrettyPrintedGoogleJson) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "refresh+tok/1=");
    network.enqueuePost(200,
        "{\n"
        "  \"access_token\": \"ya29.pretty_printed\",\n"
        "  \"expires_in\": 3599,\n"
        "  \"scope\": \"https://www.googleapis.com/auth/calendar.readonly\",\n"
        "  \"token_type\": \"Bearer\"\n"
        "}");

    std::string token = auth.getAccessToken();
    EXPECT_EQ(token, "ya29.pretty_printed");
    ASSERT_EQ(network.requests.size(), 1u);
    EXPECT_EQ(network.requests[0].method, "POST");
    // Verify special characters were URL-encoded in form body
    EXPECT_NE(network.requests[0].body.find("refresh_token=refresh%2Btok%2F1%3D"), std::string::npos);
    EXPECT_NE(network.requests[0].body.find("client_secret=secret%2B1%2F2%3D"), std::string::npos);
}

TEST_F(AuthServiceTest, GetAccessTokenReturnsCachedWhenValid) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200,
        R"({"access_token": "cached", "expires_in": 3600})");

    auth.getAccessToken();
    clock.utcTime = 2000;
    std::string token = auth.getAccessToken();
    EXPECT_EQ(token, "cached");
    EXPECT_EQ(network.requests.size(), 1u);
}

TEST_F(AuthServiceTest, GetAccessTokenRefreshesWithinExpirySafetyBuffer) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200, R"({"access_token": "first", "expires_in": 3600})");
    network.enqueuePost(200, R"({"access_token": "second", "expires_in": 3600})");

    auth.getAccessToken();
    clock.utcTime = 4550;  // within 60s of 4600 expiry
    std::string token = auth.getAccessToken();
    EXPECT_EQ(token, "second");
    EXPECT_EQ(network.requests.size(), 2u);
}

TEST_F(AuthServiceTest, InvalidateAccessTokenForcesRefresh) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200, R"({"access_token": "first", "expires_in": 3600})");
    network.enqueuePost(200, R"({"access_token": "refreshed", "expires_in": 3600})");

    EXPECT_EQ(auth.getAccessToken(), "first");
    auth.invalidateAccessToken();
    EXPECT_EQ(auth.getAccessToken(), "refreshed");
    EXPECT_EQ(network.requests.size(), 2u);
}

TEST_F(AuthServiceTest, PersistsTokensToStorage) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "refresh_tok");
    clock.utcTime = 1000;
    network.enqueuePost(200,
        R"({"access_token": "persisted", "expires_in": 3600})");

    auth.getAccessToken();
    EXPECT_EQ(storage.getString(AuthService::KEY_ACCESS_TOKEN), "persisted");
    EXPECT_EQ(storage.getString(AuthService::KEY_TOKEN_EXPIRY), "4600");
}

TEST_F(AuthServiceTest, HandleCallbackStoresRefreshTokenAndEncodesCode) {
    network.enqueuePost(200,
        "{\n  \"access_token\": \"at\",\n  \"refresh_token\": \"rt\",\n  \"expires_in\": 3600\n}");

    bool ok = auth.handleCallback("4/0Acode+123=");
    EXPECT_TRUE(ok);
    EXPECT_EQ(storage.getString(AuthService::KEY_REFRESH_TOKEN), "rt");
    EXPECT_TRUE(auth.isAuthorised());
    ASSERT_EQ(network.requests.size(), 1u);
    EXPECT_NE(network.requests[0].body.find("code=4%2F0Acode%2B123%3D"), std::string::npos);
}

TEST_F(AuthServiceTest, HandleCallbackReturnsFalseOnError) {
    network.enqueuePost(400, R"({"error": "invalid_grant"})");

    bool ok = auth.handleCallback("bad_code");
    EXPECT_FALSE(ok);
    EXPECT_FALSE(auth.isAuthorised());
}

TEST_F(AuthServiceTest, CorruptExpiryDoesNotCrash) {
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "rt");
    storage.putString(AuthService::KEY_ACCESS_TOKEN, "old");
    storage.putString(AuthService::KEY_TOKEN_EXPIRY, "garbage");
    network.enqueuePost(200, R"({"access_token": "fresh", "expires_in": 3600})");

    EXPECT_EQ(auth.getAccessToken(), "fresh");
}

TEST_F(AuthServiceTest, StartAuthFlowReturnsUrlWithEncodedState) {
    std::string url = auth.startAuthFlow("bindicator.local");
    EXPECT_NE(url.find("client_id="), std::string::npos);
    EXPECT_NE(url.find("state=device_ip"), std::string::npos);
    EXPECT_NE(url.find("callback_path"), std::string::npos);
    auto statePos = url.find("state=");
    auto nextParam = url.find("&", statePos);
    std::string stateValue = url.substr(statePos + 6,
        nextParam == std::string::npos ? std::string::npos : nextParam - statePos - 6);
    EXPECT_EQ(stateValue.find("&"), std::string::npos);
    EXPECT_EQ(stateValue.find("/"), std::string::npos);
}

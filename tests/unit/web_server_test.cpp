// ABOUTME: Tests for WebServer — route registration and request handling
// ABOUTME: Covers status, config, OAuth, and setup endpoints
#include <gtest/gtest.h>
#include "fakes/fake_http_server.h"
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "services/web_server.h"
#include "services/auth_service.h"
#include "services/calendar_service.h"
#include "services/config_service.h"
#include "app/state_provider.h"
#include "app/state.h"
#include "app/bin_type.h"
#include "services/json_utils.h"
#include <string>
#include <memory>

class FakeStateProvider : public StateProvider {
public:
    BindicatorState state = BindicatorState::IDLE;
    std::vector<BinType> dueBins;

    BindicatorState getState() const override { return state; }
    std::vector<BinType> getDueBins() const override { return dueBins; }
};

class WebServerTest : public ::testing::Test {
protected:
    FakeHttpServer httpServer;
    FakeNetwork network;
    FakeStorage storage;
    FakeClock clock;
    FakeLog log;
    ConfigService config{storage, log};
    AuthService auth{network, storage, clock, log, "cid", "csecret", "https://redir"};
    CalendarService calendar{network, auth, config, clock, log};
    FakeStateProvider stateProvider;
    std::unique_ptr<WebServer> webServer;

    void SetUp() override {
        webServer = std::make_unique<WebServer>(
            httpServer, config, auth, calendar, stateProvider);
    }
};

TEST_F(WebServerTest, GetStatusReturnsJsonWithState) {
    stateProvider.state = BindicatorState::IDLE;
    auto resp = httpServer.simulateRequest("/status", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("\"state\":\"IDLE\""), std::string::npos);
}

TEST_F(WebServerTest, GetStatusReflectsCurrentState) {
    stateProvider.state = BindicatorState::BIN_DUE;
    stateProvider.dueBins = {{"recycling", "(recycling)", Colour(0, 255, 0)}};
    auto resp = httpServer.simulateRequest("/status", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("\"state\":\"BIN_DUE\""), std::string::npos);
    EXPECT_NE(resp.body.find("recycling"), std::string::npos);
}

TEST_F(WebServerTest, GetCalendarsReturnsList) {
    // Set up auth so CalendarService can make requests
    storage.putString("oauth_refresh_token", "rt");
    network.enqueuePost(200, R"({"access_token":"at","expires_in":3600})");
    network.enqueueGet(200,
        R"({"items":[{"id":"cal1","summary":"My Calendar"},{"id":"cal2","summary":"Bins"}]})");

    auto resp = httpServer.simulateRequest("/api/calendars", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("cal1"), std::string::npos);
    EXPECT_NE(resp.body.find("My Calendar"), std::string::npos);
    EXPECT_NE(resp.body.find("cal2"), std::string::npos);
    EXPECT_NE(resp.body.find("Bins"), std::string::npos);
}

TEST_F(WebServerTest, PostWifiSetsCredentials) {
    auto resp = httpServer.simulateRequest("/api/wifi", "POST",
        R"({"ssid":"MyNetwork","password":"secret123"})");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(config.getWifiSSID(), "MyNetwork");
    EXPECT_EQ(config.getWifiPassword(), "secret123");
}

TEST_F(WebServerTest, PostCalendarSetsCalendarId) {
    auto resp = httpServer.simulateRequest("/api/calendar", "POST",
        R"({"calendar_id":"bins@group.calendar.google.com"})");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(config.getCalendarId(), "bins@group.calendar.google.com");
}

TEST_F(WebServerTest, GetConfigBinsReturnsBinTypes) {
    auto resp = httpServer.simulateRequest("/api/config/bins", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    // Default bin types include recycling and rubbish
    EXPECT_NE(resp.body.find("recycling"), std::string::npos);
    EXPECT_NE(resp.body.find("rubbish"), std::string::npos);
}

TEST_F(WebServerTest, PostConfigBinsSetsBinTypes) {
    auto resp = httpServer.simulateRequest("/api/config/bins", "POST",
        R"j([{"name":"garden","pattern":"(garden waste)","r":0,"g":128,"b":0}])j");
    EXPECT_EQ(resp.statusCode, 200);

    auto bins = config.getBinTypes();
    ASSERT_EQ(bins.size(), 1u);
    EXPECT_EQ(bins[0].name, "garden");
    EXPECT_EQ(bins[0].pattern, "(garden waste)");
    EXPECT_EQ(bins[0].colour, Colour(0, 128, 0));
}

TEST_F(WebServerTest, OAuthCallbackExchangesCode) {
    // Set up a response for the token exchange
    network.enqueuePost(200,
        R"({"access_token":"at","refresh_token":"rt","expires_in":3600})");

    auto resp = httpServer.simulateRequest("/oauth_callback?code=authcode123", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_TRUE(auth.isAuthorised());
}

TEST_F(WebServerTest, OAuthCallbackFailsWithoutCode) {
    auto resp = httpServer.simulateRequest("/oauth_callback", "GET");
    EXPECT_EQ(resp.statusCode, 400);
}

TEST_F(WebServerTest, GetOAuthReturnsAuthPage) {
    auto resp = httpServer.simulateRequest("/oauth", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("<html"), std::string::npos);
    EXPECT_NE(resp.body.find("accounts.google.com"), std::string::npos);
}

TEST_F(WebServerTest, GetRootReturnsHtml) {
    auto resp = httpServer.simulateRequest("/", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("<html"), std::string::npos);
}

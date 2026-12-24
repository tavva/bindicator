// ABOUTME: Tests for WebServer — route registration, validation, callbacks, and UI
// ABOUTME: Covers status, config, custom bins, settings, OAuth host resolution, and actions
#include <gtest/gtest.h>
#include "fakes/fake_http_server.h"
#include "fakes/fake_network.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_log.h"
#include "fakes/fake_firmware_updater.h"
#include "src/services/web_server.h"
#include "src/services/auth_service.h"
#include "src/services/calendar_service.h"
#include "src/services/config_service.h"
#include "src/app/state_provider.h"
#include "src/app/state.h"
#include "src/app/bin_type.h"
#include <string>
#include <memory>

using namespace bindicator;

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
    FakeFirmwareUpdater firmwareUpdater;
    ConfigService config{storage, log};
    AuthService auth{network, storage, clock, log, "cid", "csecret", "https://redir"};
    CalendarService calendar{network, auth, config, clock, log};
    FakeStateProvider stateProvider;
    int wifiCallbacks = 0;
    int oauthCallbacks = 0;
    int configCallbacks = 0;
    int checkCallbacks = 0;
    int doneCallbacks = 0;
    int undoCallbacks = 0;
    bool allowOtaStart = true;
    int otaStartCallbacks = 0;
    int otaProgressCallbacks = 0;
    size_t lastOtaWritten = 0;
    size_t lastOtaTotal = 0;
    int otaFinishCallbacks = 0;
    bool lastOtaSuccess = false;
    std::unique_ptr<WebServer> webServer;

    void SetUp() override {
        WebServerCallbacks cb;
        cb.onWifiUpdated = [this]() { wifiCallbacks++; };
        cb.onOAuthCompleted = [this]() { oauthCallbacks++; };
        cb.onConfigUpdated = [this]() { configCallbacks++; };
        cb.onCheckRequested = [this]() { checkCallbacks++; };
        cb.onMarkDone = [this]() { doneCallbacks++; };
        cb.onUndoDone = [this]() { undoCallbacks++; };
        cb.onOtaStart = [this]() { otaStartCallbacks++; return allowOtaStart; };
        cb.onOtaProgress = [this](size_t written, size_t total) {
            otaProgressCallbacks++;
            lastOtaWritten = written;
            lastOtaTotal = total;
        };
        cb.onOtaFinish = [this](bool success) {
            otaFinishCallbacks++;
            lastOtaSuccess = success;
        };
        webServer = std::make_unique<WebServer>(
            httpServer, network, config, auth, calendar, stateProvider,
            firmwareUpdater, cb);
    }
};

TEST_F(WebServerTest, GetStatusReturnsJsonWithStateAndMetadata) {
    stateProvider.state = BindicatorState::IDLE;
    auto resp = httpServer.simulateRequest("/status", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(resp.contentType, "application/json");
    EXPECT_NE(resp.body.find("\"state\":\"IDLE\""), std::string::npos);
    EXPECT_NE(resp.body.find("\"timezone\":\"Europe/London\""), std::string::npos);
    EXPECT_NE(resp.body.find("\"reset_hour\":3"), std::string::npos);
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
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "rt");
    network.enqueuePost(200, R"({"access_token": "at", "expires_in": 3600})");
    network.enqueueGet(200,
        R"({"items": [{"id": "cal1", "summary": "My Calendar"}, {"id": "cal2", "summary": "Bins"}]})");

    auto resp = httpServer.simulateRequest("/api/calendars", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("cal1"), std::string::npos);
    EXPECT_NE(resp.body.find("My Calendar"), std::string::npos);
    EXPECT_NE(resp.body.find("cal2"), std::string::npos);
    EXPECT_NE(resp.body.find("Bins"), std::string::npos);
}

TEST_F(WebServerTest, PostWifiSetsCredentialsAndTriggersCallback) {
    auto resp = httpServer.simulateRequest("/api/wifi", "POST",
        R"({"ssid":"MyNetwork","password":"secret123"})");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(config.getWifiSSID(), "MyNetwork");
    EXPECT_EQ(config.getWifiPassword(), "secret123");
    EXPECT_EQ(wifiCallbacks, 1);
}

TEST_F(WebServerTest, PostWifiRejectsMissingFields) {
    auto resp = httpServer.simulateRequest("/api/wifi", "POST", R"({"ssid":""})");
    EXPECT_EQ(resp.statusCode, 400);
    EXPECT_EQ(wifiCallbacks, 0);
}

TEST_F(WebServerTest, PostCalendarSetsCalendarIdAndTriggersCallback) {
    auto resp = httpServer.simulateRequest("/api/calendar", "POST",
        R"({"calendar_id":"bins@group.calendar.google.com"})");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(config.getCalendarId(), "bins@group.calendar.google.com");
    EXPECT_EQ(configCallbacks, 1);
}

TEST_F(WebServerTest, GetConfigBinsReturnsBinTypes) {
    auto resp = httpServer.simulateRequest("/api/config/bins", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(resp.contentType, "application/json");
    EXPECT_NE(resp.body.find("recycling"), std::string::npos);
    EXPECT_NE(resp.body.find("rubbish"), std::string::npos);
}

TEST_F(WebServerTest, PostConfigBinsSetsBinTypes) {
    auto resp = httpServer.simulateRequest("/api/config/bins", "POST",
        R"json([{"name":"garden","pattern":"(garden waste)","r":0,"g":128,"b":0}])json");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(configCallbacks, 1);

    auto bins = config.getBinTypes();
    ASSERT_EQ(bins.size(), 1u);
    EXPECT_EQ(bins[0].name, "garden");
    EXPECT_EQ(bins[0].pattern, "(garden waste)");
    EXPECT_EQ(bins[0].colour, Colour(0, 128, 0));
}

TEST_F(WebServerTest, PostConfigBinsRejectsMalformedJsonWithoutOverwriting) {
    auto resp = httpServer.simulateRequest("/api/config/bins", "POST", "not json");
    EXPECT_EQ(resp.statusCode, 400);
    EXPECT_EQ(config.getBinTypes().size(), 2u);  // defaults preserved

    auto respEmpty = httpServer.simulateRequest("/api/config/bins", "POST", "[]");
    EXPECT_EQ(respEmpty.statusCode, 400);
    EXPECT_EQ(config.getBinTypes().size(), 2u);
}

TEST_F(WebServerTest, SettingsEndpointReadsAndUpdatesTimezoneAndResetHour) {
    auto post = httpServer.simulateRequest("/api/config/settings", "POST",
        R"({"timezone":"America/New_York","reset_hour":4})");
    EXPECT_EQ(post.statusCode, 200);
    EXPECT_EQ(config.getTimezone(), "America/New_York");
    EXPECT_EQ(config.getResetHour(), 4);
    EXPECT_EQ(configCallbacks, 1);

    auto get = httpServer.simulateRequest("/api/config/settings", "GET");
    EXPECT_EQ(get.statusCode, 200);
    EXPECT_NE(get.body.find("America/New_York"), std::string::npos);

    auto bad = httpServer.simulateRequest("/api/config/settings", "POST",
        R"({"reset_hour":25})");
    EXPECT_EQ(bad.statusCode, 400);
}

TEST_F(WebServerTest, ActionEndpointsFireCallbacks) {
    EXPECT_EQ(httpServer.simulateRequest("/api/check", "POST").statusCode, 200);
    EXPECT_EQ(httpServer.simulateRequest("/api/done", "POST").statusCode, 200);
    EXPECT_EQ(httpServer.simulateRequest("/api/undo", "POST").statusCode, 200);
    EXPECT_EQ(checkCallbacks, 1);
    EXPECT_EQ(doneCallbacks, 1);
    EXPECT_EQ(undoCallbacks, 1);
}

TEST_F(WebServerTest, PostCheckReturnsUpcomingBinDatesForNextSixWeeks) {
    clock.setLocalDate(2026, 12, 1, 9, 0);
    storage.putString(AuthService::KEY_REFRESH_TOKEN, "rt");
    network.enqueuePost(200, R"({"access_token": "at", "expires_in": 3600})");
    network.enqueueGet(200, R"json({
      "items": [
        { "status": "confirmed", "summary": "Out (recycling)", "start": { "date": "2026-12-04" } }
      ]
    })json");

    auto resp = httpServer.simulateRequest("/api/check", "POST");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_EQ(resp.contentType, "application/json");
    EXPECT_NE(resp.body.find("\"checked\":true"), std::string::npos);
    EXPECT_NE(resp.body.find("\"window_days\":42"), std::string::npos);
    EXPECT_NE(resp.body.find("\"today\":\"2026-12-01\""), std::string::npos);
    EXPECT_NE(resp.body.find("\"name\":\"recycling\""), std::string::npos);
    EXPECT_NE(resp.body.find("\"found\":true"), std::string::npos);
    EXPECT_NE(resp.body.find("\"date\":\"2026-12-04\""), std::string::npos);
    EXPECT_NE(resp.body.find("\"name\":\"rubbish\""), std::string::npos);
    EXPECT_NE(resp.body.find("\"found\":false"), std::string::npos);
}

TEST_F(WebServerTest, OAuthCallbackExchangesCodeAndTriggersCallback) {
    network.enqueuePost(200,
        R"({"access_token": "at", "refresh_token": "rt", "expires_in": 3600})");

    auto resp = httpServer.simulateRequest("/oauth_callback?code=authcode123", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_TRUE(auth.isAuthorised());
    EXPECT_EQ(oauthCallbacks, 1);
}

TEST_F(WebServerTest, OAuthCallbackFailsWithoutCode) {
    auto resp = httpServer.simulateRequest("/oauth_callback", "GET");
    EXPECT_EQ(resp.statusCode, 400);
}

TEST_F(WebServerTest, GetOAuthUsesHostHeaderOrLocalIp) {
    auto respWithHost = httpServer.simulateRequest(
        "/oauth", "GET", "", {{"Host", "bindicator.local"}});
    EXPECT_EQ(respWithHost.statusCode, 200);
    EXPECT_NE(respWithHost.body.find("bindicator.local"), std::string::npos);

    network.connected = true;
    network.localIp = "10.0.0.42";
    auto respFallback = httpServer.simulateRequest("/oauth", "GET");
    EXPECT_EQ(respFallback.statusCode, 200);
    EXPECT_NE(respFallback.body.find("10.0.0.42"), std::string::npos);
}

TEST_F(WebServerTest, GetRootReturnsSetupAndCustomBinsUI) {
    auto resp = httpServer.simulateRequest("/", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("<!DOCTYPE html>"), std::string::npos);
    EXPECT_NE(resp.body.find("/api/config/bins"), std::string::npos);
    EXPECT_NE(resp.body.find("/api/ota"), std::string::npos);
    EXPECT_NE(resp.body.find("type=\"color\""), std::string::npos);
    EXPECT_NE(resp.body.find("scheduleStatusPoll"), std::string::npos);
}

TEST_F(WebServerTest, GetStatusIncludesFirmwareVersion) {
    auto resp = httpServer.simulateRequest("/status", "GET");
    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("\"firmware_version\":\"test-1.0.0 (app0)\""), std::string::npos);
}

TEST_F(WebServerTest, PostOtaStreamsChunksAndReportsSuccess) {
    auto resp = httpServer.simulateUpload(
        "/api/ota", "bindicator.ino.bin", {"chunk1-", "chunk2"}, 13);

    EXPECT_EQ(resp.statusCode, 200);
    EXPECT_NE(resp.body.find("\"ok\":true"), std::string::npos);
    EXPECT_NE(resp.body.find("\"bytes\":13"), std::string::npos);
    EXPECT_EQ(firmwareUpdater.beginCount, 1);
    EXPECT_EQ(firmwareUpdater.lastExpectedSize, 13u);
    EXPECT_EQ(firmwareUpdater.endCount, 1);
    EXPECT_EQ(firmwareUpdater.abortCount, 0);
    std::string written(firmwareUpdater.writtenBytes.begin(), firmwareUpdater.writtenBytes.end());
    EXPECT_EQ(written, "chunk1-chunk2");
    EXPECT_EQ(otaStartCallbacks, 1);
    EXPECT_GE(otaProgressCallbacks, 3);  // start(0) + 2 chunks
    EXPECT_EQ(lastOtaWritten, 13u);
    EXPECT_EQ(lastOtaTotal, 13u);
    EXPECT_EQ(otaFinishCallbacks, 1);
    EXPECT_TRUE(lastOtaSuccess);
}

TEST_F(WebServerTest, PostOtaRejectsMissingFile) {
    auto resp = httpServer.simulateRequest("/api/ota", "POST");
    EXPECT_EQ(resp.statusCode, 400);
    EXPECT_NE(resp.body.find("\"ok\":false"), std::string::npos);
    EXPECT_EQ(firmwareUpdater.beginCount, 0);
}

TEST_F(WebServerTest, PostOtaRejectsEmptyFileAndAborts) {
    auto resp = httpServer.simulateUpload("/api/ota", "empty.bin", {}, 0);
    EXPECT_EQ(resp.statusCode, 400);
    EXPECT_NE(resp.body.find("Empty firmware file"), std::string::npos);
    EXPECT_EQ(firmwareUpdater.abortCount, 1);
    EXPECT_EQ(firmwareUpdater.endCount, 0);
    EXPECT_EQ(otaFinishCallbacks, 1);
    EXPECT_FALSE(lastOtaSuccess);
}

TEST_F(WebServerTest, PostOtaReturns503WhenDeviceBusy) {
    allowOtaStart = false;
    auto resp = httpServer.simulateUpload("/api/ota", "fw.bin", {"abc"}, 3);
    EXPECT_EQ(resp.statusCode, 503);
    EXPECT_EQ(firmwareUpdater.beginCount, 0);
    EXPECT_EQ(otaFinishCallbacks, 1);
    EXPECT_FALSE(lastOtaSuccess);
}

TEST_F(WebServerTest, PostOtaHandlesWriteFailureAndAbortsCleanly) {
    firmwareUpdater.failOnWrite = true;
    firmwareUpdater.injectedError = "flash write error";
    auto resp = httpServer.simulateUpload("/api/ota", "fw.bin", {"abc", "def"}, 6);
    EXPECT_EQ(resp.statusCode, 500);
    EXPECT_NE(resp.body.find("flash write error"), std::string::npos);
    EXPECT_EQ(firmwareUpdater.abortCount, 1);
    EXPECT_EQ(firmwareUpdater.endCount, 0);
    EXPECT_EQ(otaFinishCallbacks, 1);
    EXPECT_FALSE(lastOtaSuccess);
}

TEST_F(WebServerTest, PostOtaHandlesAbortedUpload) {
    auto resp = httpServer.simulateUpload("/api/ota", "fw.bin", {"partial"}, 100, true);
    EXPECT_EQ(resp.statusCode, 400);
    EXPECT_EQ(firmwareUpdater.abortCount, 1);
    EXPECT_EQ(firmwareUpdater.endCount, 0);
    EXPECT_EQ(otaFinishCallbacks, 1);
    EXPECT_FALSE(lastOtaSuccess);
}

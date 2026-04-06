// ABOUTME: Route handlers for setup, config, OAuth, and status endpoints
// ABOUTME: Each handler reads/writes via injected services
#include "web_server.h"
#include "bin_type_json.h"
#include "json_utils.h"
#include <sstream>

WebServer::WebServer(HttpServer& httpServer, ConfigService& config,
                     AuthService& auth, CalendarService& calendar,
                     StateProvider& stateProvider)
    : httpServer_(httpServer), config_(config), auth_(auth),
      calendar_(calendar), stateProvider_(stateProvider) {
    registerRoutes();
}

void WebServer::registerRoutes() {
    httpServer_.on("/status", "GET", [this](const HttpRequest&) -> HttpResponse {
        auto state = stateProvider_.getState();
        auto dueBins = stateProvider_.getDueBins();
        std::ostringstream ss;
        ss << "{\"state\":\"" << stateToString(state) << "\"";
        if (!dueBins.empty()) {
            ss << ",\"due_bins\":" << bin_type_json::serialise(dueBins);
        }
        ss << "}";
        return {200, ss.str()};
    });

    httpServer_.on("/api/calendars", "GET", [this](const HttpRequest&) -> HttpResponse {
        auto calendars = calendar_.listCalendars();
        std::ostringstream ss;
        ss << "[";
        for (size_t i = 0; i < calendars.size(); i++) {
            if (i > 0) ss << ",";
            ss << "{\"id\":\"" << calendars[i].first
               << "\",\"summary\":\"" << calendars[i].second << "\"}";
        }
        ss << "]";
        return {200, ss.str()};
    });

    httpServer_.on("/api/wifi", "POST", [this](const HttpRequest& req) -> HttpResponse {
        std::string ssid = json::extractString(req.body, "ssid");
        std::string password = json::extractString(req.body, "password");
        config_.setWifiSSID(ssid);
        config_.setWifiPassword(password);
        return {200, R"({"ok":true})"};
    });

    httpServer_.on("/api/calendar", "POST", [this](const HttpRequest& req) -> HttpResponse {
        std::string calendarId = json::extractString(req.body, "calendar_id");
        config_.setCalendarId(calendarId);
        return {200, R"({"ok":true})"};
    });

    httpServer_.on("/api/config/bins", "GET", [this](const HttpRequest&) -> HttpResponse {
        auto bins = config_.getBinTypes();
        return {200, bin_type_json::serialise(bins)};
    });

    httpServer_.on("/api/config/bins", "POST", [this](const HttpRequest& req) -> HttpResponse {
        auto bins = bin_type_json::parse(req.body);
        config_.setBinTypes(bins);
        return {200, R"({"ok":true})"};
    });

    httpServer_.on("/oauth_callback", "GET", [this](const HttpRequest& req) -> HttpResponse {
        auto it = req.params.find("code");
        if (it == req.params.end() || it->second.empty()) {
            return {400, R"({"error":"missing code parameter"})"};
        }
        bool success = auth_.handleCallback(it->second);
        if (success) {
            return {200, "<html><body><h1>Authorisation successful</h1>"
                         "<p>You can close this window.</p></body></html>"};
        }
        return {500, R"({"error":"token exchange failed"})"};
    });

    httpServer_.on("/oauth", "GET", [this](const HttpRequest&) -> HttpResponse {
        std::string authUrl = auth_.startAuthFlow("192.168.4.1");
        std::ostringstream ss;
        ss << "<html><head><title>Bindicator Setup</title></head><body>"
           << "<h1>Authorise Google Calendar</h1>"
           << "<p><a href=\"" << authUrl << "\">Sign in with Google</a></p>"
           << "</body></html>";
        return {200, ss.str()};
    });

    httpServer_.on("/", "GET", [this](const HttpRequest&) -> HttpResponse {
        auto state = stateProvider_.getState();
        std::ostringstream ss;
        ss << "<html><head><title>Bindicator</title></head><body>"
           << "<h1>Bindicator</h1>"
           << "<p>State: " << stateToString(state) << "</p>"
           << "<p><a href=\"/oauth\">Setup OAuth</a></p>"
           << "</body></html>";
        return {200, ss.str()};
    });
}

// ABOUTME: Typed access to persistent configuration with defaults
// ABOUTME: Wraps Storage with named getters/setters and bin type serialisation
#pragma once

#include "platform/storage.h"
#include "platform/log.h"
#include "app/bin_type.h"
#include <string>
#include <vector>

class ConfigService {
public:
    ConfigService(Storage& storage, Log& log);

    std::string getWifiSSID() const;
    void setWifiSSID(const std::string& ssid);

    std::string getWifiPassword() const;
    void setWifiPassword(const std::string& password);

    std::string getCalendarId() const;
    void setCalendarId(const std::string& id);

    int getResetHour() const;
    void setResetHour(int hour);

    std::string getTimezone() const;
    void setTimezone(const std::string& tz);

    std::vector<BinType> getBinTypes() const;
    void setBinTypes(const std::vector<BinType>& types);

    bool isConfigured() const;

private:
    Storage& storage_;

    static const char* KEY_WIFI_SSID;
    static const char* KEY_WIFI_PASSWORD;
    static const char* KEY_CALENDAR_ID;
    static const char* KEY_RESET_HOUR;
    static const char* KEY_TIMEZONE;
    static const char* KEY_BIN_TYPES;
    static const char* KEY_OAUTH_REFRESH_TOKEN;

    static const char* DEFAULT_BIN_TYPES_JSON;
};

// ABOUTME: ConfigService implementation with JSON serialisation for bin types
// ABOUTME: All values stored as strings via the Storage interface
#include "config_service.h"
#include "bin_type_json.h"

const char* ConfigService::KEY_WIFI_SSID = "wifi_ssid";
const char* ConfigService::KEY_WIFI_PASSWORD = "wifi_password";
const char* ConfigService::KEY_CALENDAR_ID = "calendar_id";
const char* ConfigService::KEY_RESET_HOUR = "reset_hour";
const char* ConfigService::KEY_TIMEZONE = "timezone";
const char* ConfigService::KEY_BIN_TYPES = "bin_types";
const char* ConfigService::KEY_OAUTH_REFRESH_TOKEN = "oauth_refresh_token";

const char* ConfigService::DEFAULT_BIN_TYPES_JSON =
    R"json([{"name":"recycling","pattern":"(recycling)","r":0,"g":255,"b":0},)json"
    R"json({"name":"rubbish","pattern":"(rubbish)","r":255,"g":0,"b":0}])json";

ConfigService::ConfigService(Storage& storage, Log& log) : storage_(storage) {
    (void)log;
}

std::string ConfigService::getWifiSSID() const {
    return storage_.getString(KEY_WIFI_SSID);
}

void ConfigService::setWifiSSID(const std::string& ssid) {
    storage_.putString(KEY_WIFI_SSID, ssid);
}

std::string ConfigService::getWifiPassword() const {
    return storage_.getString(KEY_WIFI_PASSWORD);
}

void ConfigService::setWifiPassword(const std::string& password) {
    storage_.putString(KEY_WIFI_PASSWORD, password);
}

std::string ConfigService::getCalendarId() const {
    return storage_.getString(KEY_CALENDAR_ID, "primary");
}

void ConfigService::setCalendarId(const std::string& id) {
    storage_.putString(KEY_CALENDAR_ID, id);
}

int ConfigService::getResetHour() const {
    std::string val = storage_.getString(KEY_RESET_HOUR, "3");
    return std::stoi(val);
}

void ConfigService::setResetHour(int hour) {
    storage_.putString(KEY_RESET_HOUR, std::to_string(hour));
}

std::string ConfigService::getTimezone() const {
    return storage_.getString(KEY_TIMEZONE, "Europe/London");
}

void ConfigService::setTimezone(const std::string& tz) {
    storage_.putString(KEY_TIMEZONE, tz);
}

std::vector<BinType> ConfigService::getBinTypes() const {
    std::string json = storage_.getString(KEY_BIN_TYPES, DEFAULT_BIN_TYPES_JSON);
    return bin_type_json::parse(json);
}

void ConfigService::setBinTypes(const std::vector<BinType>& types) {
    storage_.putString(KEY_BIN_TYPES, bin_type_json::serialise(types));
}

bool ConfigService::isConfigured() const {
    return !getWifiSSID().empty() &&
           !getWifiPassword().empty() &&
           !storage_.getString(KEY_OAUTH_REFRESH_TOKEN).empty();
}

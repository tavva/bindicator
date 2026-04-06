// ABOUTME: ESP32 Preferences storage implementation
// ABOUTME: Ported from config_manager's Preferences usage
#include "platform_esp32/esp32_storage.h"

const char* Esp32Storage::NAMESPACE = "bindicator";

Esp32Storage::Esp32Storage() {
    prefs_.begin(NAMESPACE, false);
}

std::string Esp32Storage::getString(const std::string& key,
                                     const std::string& defaultValue) {
    String val = prefs_.getString(key.c_str(), defaultValue.c_str());
    return std::string(val.c_str());
}

void Esp32Storage::putString(const std::string& key, const std::string& value) {
    prefs_.putString(key.c_str(), value.c_str());
}

void Esp32Storage::remove(const std::string& key) {
    prefs_.remove(key.c_str());
}

void Esp32Storage::clear() {
    prefs_.clear();
}

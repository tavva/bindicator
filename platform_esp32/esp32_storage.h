// ABOUTME: ESP32 key-value storage wrapping the Preferences library
// ABOUTME: Uses a single namespace for all keys
#pragma once

#include <Preferences.h>
#include "platform/storage.h"

class Esp32Storage : public Storage {
public:
    Esp32Storage();

    std::string getString(const std::string& key,
                          const std::string& defaultValue = "") override;
    void putString(const std::string& key, const std::string& value) override;
    void remove(const std::string& key) override;
    void clear() override;

private:
    Preferences prefs_;
    static const char* NAMESPACE;
};

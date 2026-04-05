// ABOUTME: Abstract interface for key-value persistence
// ABOUTME: ESP32 wraps Preferences; simulator uses a JSON file
#pragma once

#include <string>

class Storage {
public:
    virtual std::string getString(const std::string& key,
                                  const std::string& defaultValue = "") = 0;
    virtual void putString(const std::string& key, const std::string& value) = 0;
    virtual void remove(const std::string& key) = 0;
    virtual void clear() = 0;
    virtual ~Storage() = default;
};

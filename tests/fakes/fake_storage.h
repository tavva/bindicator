// ABOUTME: In-memory key-value store for testing
// ABOUTME: Implements Storage interface with a std::map backing store
#pragma once

#include "src/platform/storage.h"
#include <map>

namespace bindicator {

class FakeStorage : public Storage {
public:
    std::map<std::string, std::string> data;

    std::string getString(const std::string& key,
                          const std::string& defaultValue = "") override {
        auto it = data.find(key);
        return (it != data.end()) ? it->second : defaultValue;
    }

    void putString(const std::string& key, const std::string& value) override {
        data[key] = value;
    }

    void remove(const std::string& key) override {
        data.erase(key);
    }

    void clear() override {
        data.clear();
    }
};

}  // namespace bindicator

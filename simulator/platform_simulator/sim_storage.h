// ABOUTME: Simulator key-value storage backed by a JSON file
// ABOUTME: Ported from mocks/Preferences.cpp; reads/writes simulator-state.json
#pragma once

#include "platform/storage.h"
#include <map>
#include <mutex>

class SimStorage : public Storage {
public:
    explicit SimStorage(const std::string& filename = "simulator-state.json");

    std::string getString(const std::string& key,
                          const std::string& defaultValue = "") override;
    void putString(const std::string& key, const std::string& value) override;
    void remove(const std::string& key) override;
    void clear() override;

private:
    std::string filename_;
    std::map<std::string, std::string> data_;
    std::mutex mutex_;

    void load();
    void save();
};

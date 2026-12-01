// ABOUTME: Simulator key-value storage backed by a flat file
// ABOUTME: Reads/writes simulator-state.json (or in-memory if SIMULATOR_EPHEMERAL=1)
#pragma once

#include "src/platform/storage.h"
#include <map>
#include <mutex>

namespace bindicator {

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

}  // namespace bindicator

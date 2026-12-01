// ABOUTME: Key-value file storage for simulator persistence across runs
// ABOUTME: Thread-safe map backed by a key=value file
#include "sim_storage.h"
#include <fstream>
#include <cstdlib>

namespace bindicator {

SimStorage::SimStorage(const std::string& filename) : filename_(filename) {
    const char* ephemeral = getenv("SIMULATOR_EPHEMERAL");
    if (ephemeral && std::string(ephemeral) == "1") {
        filename_ = "";  // in-memory only
    }
    load();
}

std::string SimStorage::getString(const std::string& key,
                                   const std::string& defaultValue) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = data_.find(key);
    if (it == data_.end()) return defaultValue;
    return it->second;
}

void SimStorage::putString(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    data_[key] = value;
    save();
}

void SimStorage::remove(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    data_.erase(key);
    save();
}

void SimStorage::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    data_.clear();
    save();
}

void SimStorage::load() {
    if (filename_.empty()) return;

    std::ifstream file(filename_);
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        size_t pos = line.find('=');
        if (pos != std::string::npos) {
            data_[line.substr(0, pos)] = line.substr(pos + 1);
        }
    }
}

void SimStorage::save() {
    if (filename_.empty()) return;

    std::ofstream file(filename_);
    if (!file.is_open()) return;

    for (const auto& kv : data_) {
        file << kv.first << "=" << kv.second << "\n";
    }
}

}  // namespace bindicator

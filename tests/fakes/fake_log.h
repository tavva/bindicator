// ABOUTME: Captures log messages for assertion in tests
// ABOUTME: Stores messages in a vector; no output by default
#pragma once

#include "src/platform/log.h"
#include <vector>
#include <string>

namespace bindicator {

struct LogEntry {
    LogLevel level;
    std::string tag;
    std::string message;
};

class FakeLog : public Log {
public:
    std::vector<LogEntry> entries;

    void log(LogLevel level, const char* tag, const char* message) override {
        entries.push_back({level, tag, message});
    }

    bool hasError() const {
        for (const auto& e : entries)
            if (e.level == LogLevel::ERROR) return true;
        return false;
    }
};

}  // namespace bindicator

// ABOUTME: Fake FirmwareUpdater for unit tests — records chunks, errors, reboots, and validation
// ABOUTME: Allows tests to inject failures at begin, write, or end stages
#pragma once

#include "src/platform/firmware_updater.h"
#include <cstdint>
#include <string>
#include <vector>

namespace bindicator {

class FakeFirmwareUpdater : public FirmwareUpdater {
public:
    bool failOnBegin = false;
    bool failOnWrite = false;
    bool failOnEnd = false;
    std::string injectedError = "simulated flash error";
    std::string version = "test-1.0.0 (app0)";

    int beginCount = 0;
    int endCount = 0;
    int abortCount = 0;
    int rebootCount = 0;
    int markValidCount = 0;
    size_t lastExpectedSize = 0;
    std::vector<uint8_t> writtenBytes;

    bool begin(size_t expectedSize) override {
        beginCount++;
        lastExpectedSize = expectedSize;
        writtenBytes.clear();
        lastError_.clear();
        if (failOnBegin) {
            lastError_ = injectedError;
            return false;
        }
        return true;
    }

    bool write(const uint8_t* data, size_t len) override {
        if (failOnWrite) {
            lastError_ = injectedError;
            return false;
        }
        if (data && len > 0) {
            writtenBytes.insert(writtenBytes.end(), data, data + len);
        }
        return true;
    }

    bool end() override {
        endCount++;
        if (failOnEnd) {
            lastError_ = injectedError;
            return false;
        }
        return true;
    }

    void abort() override {
        abortCount++;
    }

    std::string lastError() const override {
        return lastError_;
    }

    std::string currentVersion() const override {
        return version;
    }

    void reboot() override {
        rebootCount++;
    }

    void markCurrentFirmwareValid() override {
        markValidCount++;
    }

private:
    std::string lastError_;
};

}  // namespace bindicator

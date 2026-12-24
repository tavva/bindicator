// ABOUTME: Desktop simulator firmware updater — logs uploads and simulates OTA lifecycle
// ABOUTME: Keeps the simulator running after an upload instead of exiting the process
#pragma once

#include "src/platform/firmware_updater.h"
#include "src/platform/log.h"
#include <string>

namespace bindicator {

class SimFirmwareUpdater : public FirmwareUpdater {
public:
    explicit SimFirmwareUpdater(Log& log);

    bool begin(size_t expectedSize) override;
    bool write(const uint8_t* data, size_t len) override;
    bool end() override;
    void abort() override;
    std::string lastError() const override;
    std::string currentVersion() const override;
    void reboot() override;
    void markCurrentFirmwareValid() override;

private:
    Log& log_;
    std::string lastError_;
    size_t bytesWritten_ = 0;
    bool active_ = false;
    int uploadCount_ = 0;
};

}  // namespace bindicator

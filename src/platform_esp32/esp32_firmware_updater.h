// ABOUTME: ESP32-S3 OTA firmware updater using Arduino Update and ESP-IDF rollback APIs
// ABOUTME: Defers OTA validity confirmation until App verifies network and server health
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_FIRMWARE_UPDATER_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_FIRMWARE_UPDATER_H

#include "src/platform/firmware_updater.h"
#include "src/platform/log.h"
#include <string>

namespace bindicator {

class Esp32FirmwareUpdater : public FirmwareUpdater {
public:
    explicit Esp32FirmwareUpdater(Log& log);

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
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_FIRMWARE_UPDATER_H

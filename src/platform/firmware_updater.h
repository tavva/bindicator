// ABOUTME: Abstract interface for over-the-air firmware updates and rollback confirmation
// ABOUTME: Isolates ESP32 Update/esp_ota APIs so OTA logic can be tested on host and simulator
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_FIRMWARE_UPDATER_H
#define BINDICATOR_SRC_PLATFORM_FIRMWARE_UPDATER_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace bindicator {

class FirmwareUpdater {
public:
    virtual ~FirmwareUpdater() = default;

    // Begin receiving a new firmware image. expectedSize may be 0 if unknown.
    virtual bool begin(size_t expectedSize) = 0;

    // Write the next chunk of firmware bytes to flash.
    virtual bool write(const uint8_t* data, size_t len) = 0;

    // Finalise and validate the written firmware image.
    virtual bool end() = 0;

    // Abort an in-progress update and discard partial data.
    virtual void abort() = 0;

    // Human-readable description of the most recent error, or empty if none.
    virtual std::string lastError() const = 0;

    // Identifies the currently running firmware build (shown in UI and /status).
    virtual std::string currentVersion() const = 0;

    // Reboot the device to boot into the newly flashed firmware.
    virtual void reboot() = 0;

    // Mark the running OTA image as valid, cancelling automatic bootloader rollback.
    virtual void markCurrentFirmwareValid() = 0;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_FIRMWARE_UPDATER_H

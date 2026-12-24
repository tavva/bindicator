// ABOUTME: ESP32-S3 OTA firmware updater implementation using Arduino Update and esp_ota_ops
// ABOUTME: Overrides Arduino's weak verifyRollbackLater() hook to prevent premature confirmation
#include "src/platform_esp32/esp32_firmware_updater.h"
#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>

// Override Arduino ESP32's weak C hook so newly flashed OTA images remain in
// ESP_OTA_IMG_PENDING_VERIFY until App confirms Wi-Fi and HTTP server health.
extern "C" bool verifyRollbackLater() {
    return true;
}

namespace bindicator {

#ifndef BINDICATOR_VERSION
#define BINDICATOR_VERSION __DATE__ " " __TIME__
#endif

Esp32FirmwareUpdater::Esp32FirmwareUpdater(Log& log) : log_(log) {}

bool Esp32FirmwareUpdater::begin(size_t expectedSize) {
    lastError_.clear();
    bytesWritten_ = 0;

    if (active_) {
        Update.abort();
        active_ = false;
    }

    size_t freeSpace = ESP.getFreeSketchSpace();
    if (expectedSize > 0 && expectedSize > freeSpace) {
        lastError_ = "Firmware exceeds available OTA partition space (" +
                     std::to_string(expectedSize) + " > " +
                     std::to_string(freeSpace) + " bytes)";
        log_.error("OTA", lastError_.c_str());
        return false;
    }

    // Use UPDATE_SIZE_UNKNOWN so multipart framing overhead in Content-Length
    // does not cause Update.end() to reject a valid firmware binary.
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
        lastError_ = Update.errorString();
        log_.error("OTA", ("Update.begin failed: " + lastError_).c_str());
        return false;
    }

    active_ = true;
    log_.info("OTA", "OTA update started");
    return true;
}

bool Esp32FirmwareUpdater::write(const uint8_t* data, size_t len) {
    if (!active_) {
        lastError_ = "OTA update not started";
        return false;
    }
    if (len == 0) {
        return true;
    }

    size_t written = Update.write(const_cast<uint8_t*>(data), len);
    delay(0);  // Yield to feed watchdog during flash writes
    if (written != len) {
        lastError_ = Update.errorString();
        log_.error("OTA", ("Update.write failed: " + lastError_).c_str());
        return false;
    }

    bytesWritten_ += written;
    return true;
}

bool Esp32FirmwareUpdater::end() {
    if (!active_) {
        lastError_ = "OTA update not started";
        return false;
    }

    active_ = false;
    if (bytesWritten_ == 0) {
        Update.abort();
        lastError_ = "Empty firmware image";
        log_.error("OTA", lastError_.c_str());
        return false;
    }

    if (!Update.end(true)) {
        lastError_ = Update.errorString();
        log_.error("OTA", ("Update.end failed: " + lastError_).c_str());
        return false;
    }

    log_.info("OTA", ("OTA update complete (" + std::to_string(bytesWritten_) + " bytes)").c_str());
    return true;
}

void Esp32FirmwareUpdater::abort() {
    if (active_) {
        Update.abort();
        active_ = false;
        log_.warn("OTA", "OTA update aborted");
    }
}

std::string Esp32FirmwareUpdater::lastError() const {
    return lastError_;
}

std::string Esp32FirmwareUpdater::currentVersion() const {
    std::string version = BINDICATOR_VERSION;
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (running && running->label[0] != '\0') {
        version += " (";
        version += running->label;
        version += ")";
    }
    return version;
}

void Esp32FirmwareUpdater::reboot() {
    log_.info("OTA", "Rebooting into new firmware");
    delay(50);
    ESP.restart();
}

void Esp32FirmwareUpdater::markCurrentFirmwareValid() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    if (!running) {
        return;
    }

    esp_ota_img_states_t otaState;
    if (esp_ota_get_state_partition(running, &otaState) == ESP_OK &&
        otaState == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
        if (err == ESP_OK) {
            log_.info("OTA", "Confirmed new firmware valid; automatic rollback cancelled");
        } else {
            log_.error("OTA", "Failed to mark OTA firmware valid");
        }
    }
}

}  // namespace bindicator

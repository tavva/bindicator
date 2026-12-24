// ABOUTME: Desktop simulator firmware updater implementation
// ABOUTME: Records simulated OTA uploads and bumps simulated build version on reboot
#include "sim_firmware_updater.h"

namespace bindicator {

SimFirmwareUpdater::SimFirmwareUpdater(Log& log) : log_(log) {}

bool SimFirmwareUpdater::begin(size_t expectedSize) {
    lastError_.clear();
    bytesWritten_ = 0;
    active_ = true;
    log_.info("SimOTA", ("OTA upload started (expected " +
                         std::to_string(expectedSize) + " bytes)").c_str());
    return true;
}

bool SimFirmwareUpdater::write(const uint8_t* /*data*/, size_t len) {
    if (!active_) {
        lastError_ = "OTA update not started";
        return false;
    }
    bytesWritten_ += len;
    return true;
}

bool SimFirmwareUpdater::end() {
    if (!active_) {
        lastError_ = "OTA update not started";
        return false;
    }
    active_ = false;
    if (bytesWritten_ == 0) {
        lastError_ = "Empty firmware image";
        return false;
    }
    uploadCount_++;
    log_.info("SimOTA", ("OTA upload complete (" + std::to_string(bytesWritten_) +
                         " bytes)").c_str());
    return true;
}

void SimFirmwareUpdater::abort() {
    if (active_) {
        active_ = false;
        log_.warn("SimOTA", "OTA upload aborted");
    }
}

std::string SimFirmwareUpdater::lastError() const {
    return lastError_;
}

std::string SimFirmwareUpdater::currentVersion() const {
    std::string version = "simulator (" __DATE__ " " __TIME__ ")";
    if (uploadCount_ > 0) {
        version += " +ota#" + std::to_string(uploadCount_);
    }
    return version;
}

void SimFirmwareUpdater::reboot() {
    log_.info("SimOTA", "Simulated reboot after OTA update");
}

void SimFirmwareUpdater::markCurrentFirmwareValid() {
    log_.info("SimOTA", "Firmware marked valid (simulated)");
}

}  // namespace bindicator

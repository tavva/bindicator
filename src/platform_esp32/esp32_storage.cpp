// ABOUTME: ESP32 Preferences storage implementation
// ABOUTME: Opens NVS on first use (never in global ctor) and guards with a mutex
#include "src/platform_esp32/esp32_storage.h"

namespace bindicator {

const char* Esp32Storage::NAMESPACE = "bindicator";

Esp32Storage::~Esp32Storage() {
    if (open_) {
        prefs_.end();
    }
    if (mutex_) {
        vSemaphoreDelete(mutex_);
    }
}

void Esp32Storage::begin() {
    ensureOpen();
}

void Esp32Storage::ensureOpen() {
    if (!mutex_) {
        mutex_ = xSemaphoreCreateMutex();
    }
    if (!open_) {
        open_ = prefs_.begin(NAMESPACE, false);
    }
}

std::string Esp32Storage::getString(const std::string& key,
                                     const std::string& defaultValue) {
    ensureOpen();
    std::string result = defaultValue;
    if (xSemaphoreTake(mutex_, portMAX_DELAY) == pdTRUE) {
        if (open_) {
            String val = prefs_.getString(key.c_str(), defaultValue.c_str());
            result = std::string(val.c_str());
        }
        xSemaphoreGive(mutex_);
    }
    return result;
}

void Esp32Storage::putString(const std::string& key, const std::string& value) {
    ensureOpen();
    if (xSemaphoreTake(mutex_, portMAX_DELAY) == pdTRUE) {
        if (open_) {
            prefs_.putString(key.c_str(), value.c_str());
        }
        xSemaphoreGive(mutex_);
    }
}

void Esp32Storage::remove(const std::string& key) {
    ensureOpen();
    if (xSemaphoreTake(mutex_, portMAX_DELAY) == pdTRUE) {
        if (open_) {
            prefs_.remove(key.c_str());
        }
        xSemaphoreGive(mutex_);
    }
}

void Esp32Storage::clear() {
    ensureOpen();
    if (xSemaphoreTake(mutex_, portMAX_DELAY) == pdTRUE) {
        if (open_) {
            prefs_.clear();
        }
        xSemaphoreGive(mutex_);
    }
}

}  // namespace bindicator

// ABOUTME: ESP32 key-value storage wrapping the Preferences library
// ABOUTME: Lazily opens NVS after boot and synchronises cross-core access
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_STORAGE_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_STORAGE_H

#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "src/platform/storage.h"

namespace bindicator {

class Esp32Storage : public Storage {
public:
    Esp32Storage() = default;
    ~Esp32Storage() override;

    void begin();
    std::string getString(const std::string& key,
                          const std::string& defaultValue = "") override;
    void putString(const std::string& key, const std::string& value) override;
    void remove(const std::string& key) override;
    void clear() override;

private:
    Preferences prefs_;
    SemaphoreHandle_t mutex_ = nullptr;
    bool open_ = false;
    static const char* NAMESPACE;

    void ensureOpen();
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_STORAGE_H

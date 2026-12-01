// ABOUTME: ESP32 button input with debouncing and long-press detection
// ABOUTME: Filters mechanical switch bounce before emitting press events
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_INPUT_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_INPUT_H

#include <Arduino.h>
#include "src/platform/input.h"

namespace bindicator {

class Esp32Input : public Input {
public:
    explicit Esp32Input(uint8_t pin, unsigned long longPressMs = 3000,
                        unsigned long debounceMs = 50);

    InputEvent poll() override;

private:
    const uint8_t pin_;
    const unsigned long longPressMs_;
    const unsigned long debounceMs_;

    bool lastRawState_ = HIGH;
    bool stableState_ = HIGH;
    unsigned long lastBounceAt_ = 0;
    unsigned long pressedAt_ = 0;
    bool longPressHandled_ = false;
    bool begun_ = false;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_INPUT_H

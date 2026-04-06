// ABOUTME: ESP32 button input with debouncing and long-press detection
// ABOUTME: Ported from button_handler's polling logic
#pragma once

#include <Arduino.h>
#include "platform/input.h"

class Esp32Input : public Input {
public:
    explicit Esp32Input(uint8_t pin, unsigned long longPressMs = 3000);

    InputEvent poll() override;

private:
    const uint8_t pin_;
    const unsigned long longPressMs_;

    bool lastState_ = HIGH;
    unsigned long pressedAt_ = 0;
    bool longPressHandled_ = false;
    bool begun_ = false;
};

// ABOUTME: ESP32 button input polling with debounce and long-press
// ABOUTME: Ported from button_handler's task-based state machine
#include "platform_esp32/esp32_input.h"

Esp32Input::Esp32Input(uint8_t pin, unsigned long longPressMs)
    : pin_(pin), longPressMs_(longPressMs) {}

InputEvent Esp32Input::poll() {
    if (!begun_) {
        pinMode(pin_, INPUT_PULLUP);
        begun_ = true;
    }

    bool current = digitalRead(pin_);
    InputEvent event = InputEvent::NONE;

    // Button press detected (active low)
    if (current == LOW && lastState_ == HIGH) {
        pressedAt_ = millis();
        longPressHandled_ = false;
    }
    // Button held — check for long press
    else if (current == LOW && !longPressHandled_) {
        if (millis() - pressedAt_ >= longPressMs_) {
            event = InputEvent::LONG_PRESS;
            longPressHandled_ = true;
        }
    }
    // Button released — check for short press
    else if (current == HIGH && lastState_ == LOW) {
        if (!longPressHandled_ && (millis() - pressedAt_ < longPressMs_)) {
            event = InputEvent::SHORT_PRESS;
        }
    }

    lastState_ = current;
    return event;
}

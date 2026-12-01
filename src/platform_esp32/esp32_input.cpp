// ABOUTME: ESP32 button input polling with debounce and long-press detection
// ABOUTME: Active-low button on INPUT_PULLUP pin
#include "src/platform_esp32/esp32_input.h"

namespace bindicator {

Esp32Input::Esp32Input(uint8_t pin, unsigned long longPressMs,
                       unsigned long debounceMs)
    : pin_(pin), longPressMs_(longPressMs), debounceMs_(debounceMs) {}

InputEvent Esp32Input::poll() {
    if (!begun_) {
        pinMode(pin_, INPUT_PULLUP);
        begun_ = true;
    }

    unsigned long now = millis();
    bool raw = digitalRead(pin_);

    if (raw != lastRawState_) {
        lastBounceAt_ = now;
        lastRawState_ = raw;
    }

    InputEvent event = InputEvent::NONE;

    if ((now - lastBounceAt_) >= debounceMs_) {
        if (raw != stableState_) {
            stableState_ = raw;
            if (stableState_ == LOW) {
                pressedAt_ = now;
                longPressHandled_ = false;
            } else {
                // Released
                if (!longPressHandled_ && (now - pressedAt_ < longPressMs_)) {
                    event = InputEvent::SHORT_PRESS;
                }
            }
        } else if (stableState_ == LOW && !longPressHandled_) {
            if (now - pressedAt_ >= longPressMs_) {
                event = InputEvent::LONG_PRESS;
                longPressHandled_ = true;
            }
        }
    }

    return event;
}

}  // namespace bindicator

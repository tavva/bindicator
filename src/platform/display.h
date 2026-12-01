// ABOUTME: Abstract interface for pixel display hardware
// ABOUTME: ESP32 implementation drives LED matrix; simulator uses ncurses
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_DISPLAY_H
#define BINDICATOR_SRC_PLATFORM_DISPLAY_H

#include <cstdint>
#include "src/app/colour.h"

namespace bindicator {

class Display {
public:
    virtual void setPixel(uint8_t x, uint8_t y, Colour colour) = 0;
    virtual void clear() = 0;
    virtual void show() = 0;
    virtual void setBrightness(uint8_t level) = 0;
    virtual uint8_t width() const = 0;
    virtual uint8_t height() const = 0;
    virtual ~Display() = default;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_DISPLAY_H

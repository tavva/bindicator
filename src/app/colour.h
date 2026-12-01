// ABOUTME: RGB colour representation for LED display
// ABOUTME: Used by BinType and Renderer for pixel colours
#pragma once
#ifndef BINDICATOR_SRC_APP_COLOUR_H
#define BINDICATOR_SRC_APP_COLOUR_H

#include <cstdint>

namespace bindicator {

struct Colour {
    uint8_t r;
    uint8_t g;
    uint8_t b;

    Colour(uint8_t red = 0, uint8_t green = 0, uint8_t blue = 0)
        : r(red), g(green), b(blue) {}

    bool operator==(const Colour& other) const {
        return r == other.r && g == other.g && b == other.b;
    }
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_COLOUR_H

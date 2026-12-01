// ABOUTME: Records pixel operations for display assertions in tests
// ABOUTME: Exposes pixel buffer and call counts for verification
#pragma once

#include "src/platform/display.h"
#include <vector>

namespace bindicator {

class FakeDisplay : public Display {
public:
    static const uint8_t W = 8;
    static const uint8_t H = 8;
    Colour pixels[H][W] = {};
    int showCount = 0;
    int clearCount = 0;
    uint8_t brightnessLevel = 128;

    void setPixel(uint8_t x, uint8_t y, Colour colour) override {
        if (x < W && y < H) pixels[y][x] = colour;
    }
    void clear() override {
        clearCount++;
        for (auto& row : pixels)
            for (auto& p : row) p = Colour();
    }
    void show() override { showCount++; }
    void setBrightness(uint8_t level) override { brightnessLevel = level; }
    uint8_t width() const override { return W; }
    uint8_t height() const override { return H; }
};

}  // namespace bindicator

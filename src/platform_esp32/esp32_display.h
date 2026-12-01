// ABOUTME: ESP32 display implementation wrapping Adafruit_NeoPixel
// ABOUTME: Maps (x,y) coordinates to linear pixel index with 180-degree rotation
#pragma once
#ifndef BINDICATOR_SRC_PLATFORM_ESP32_ESP32_DISPLAY_H
#define BINDICATOR_SRC_PLATFORM_ESP32_ESP32_DISPLAY_H

#include <Adafruit_NeoPixel.h>
#include "src/platform/display.h"

namespace bindicator {

class Esp32Display : public Display {
public:
    Esp32Display(uint8_t pin, uint16_t numPixels, uint8_t brightness);

    void begin();
    void setPixel(uint8_t x, uint8_t y, Colour colour) override;
    void clear() override;
    void show() override;
    void setBrightness(uint8_t level) override;
    uint8_t width() const override;
    uint8_t height() const override;

private:
    static const uint8_t MATRIX_WIDTH = 8;
    static const uint8_t MATRIX_HEIGHT = 8;

    Adafruit_NeoPixel matrix_;
    uint8_t brightness_;
    bool begun_ = false;

    void ensureBegun();
    uint16_t toLinear(uint8_t x, uint8_t y) const;
    uint16_t rotate180(uint16_t pixel) const;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_PLATFORM_ESP32_ESP32_DISPLAY_H

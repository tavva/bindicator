// ABOUTME: ESP32 display wrapping Adafruit_NeoPixel for 8x8 LED matrix
// ABOUTME: Applies 180-degree rotation so (0,0) is top-left when mounted
#include "src/platform_esp32/esp32_display.h"

namespace bindicator {

Esp32Display::Esp32Display(uint8_t pin, uint16_t numPixels, uint8_t brightness)
    : matrix_(numPixels, pin, NEO_RGB + NEO_KHZ800),
      brightness_(brightness) {}

void Esp32Display::begin() {
    if (begun_) return;
    matrix_.begin();
    matrix_.setBrightness(brightness_);
    matrix_.clear();
    matrix_.show();
    begun_ = true;
}

void Esp32Display::ensureBegun() {
    if (!begun_) {
        begin();
    }
}

void Esp32Display::setPixel(uint8_t x, uint8_t y, Colour colour) {
    ensureBegun();
    if (x >= MATRIX_WIDTH || y >= MATRIX_HEIGHT) return;
    uint16_t pixel = rotate180(toLinear(x, y));
    matrix_.setPixelColor(pixel, matrix_.Color(colour.r, colour.g, colour.b));
}

void Esp32Display::clear() {
    ensureBegun();
    matrix_.clear();
}

void Esp32Display::show() {
    ensureBegun();
    matrix_.show();
}

void Esp32Display::setBrightness(uint8_t level) {
    ensureBegun();
    brightness_ = level;
    matrix_.setBrightness(level);
}

uint8_t Esp32Display::width() const {
    return MATRIX_WIDTH;
}

uint8_t Esp32Display::height() const {
    return MATRIX_HEIGHT;
}

uint16_t Esp32Display::toLinear(uint8_t x, uint8_t y) const {
    return y * MATRIX_WIDTH + x;
}

uint16_t Esp32Display::rotate180(uint16_t pixel) const {
    uint8_t x = pixel % MATRIX_WIDTH;
    uint8_t y = pixel / MATRIX_WIDTH;
    return ((MATRIX_HEIGHT - 1 - y) * MATRIX_WIDTH) + (MATRIX_WIDTH - 1 - x);
}

}  // namespace bindicator

// ABOUTME: ncurses-based 8x8 LED matrix display for the simulator
// ABOUTME: Renders coloured pixels as pairs of characters in a terminal grid
#pragma once

#include <ncurses.h>
#include <mutex>
#include <cstdint>
#include "src/platform/display.h"
#include "src/app/colour.h"

namespace bindicator {

class SimDisplay : public Display {
public:
    SimDisplay();
    ~SimDisplay() override;

    void setPixel(uint8_t x, uint8_t y, Colour colour) override;
    void clear() override;
    void show() override;
    void setBrightness(uint8_t level) override;
    uint8_t width() const override;
    uint8_t height() const override;

    // ncurses lifecycle — called from main
    void initScreen();
    void cleanupScreen();
    WINDOW* matrixWindow() const { return matrixWin_; }

private:
    static const uint8_t MATRIX_WIDTH = 8;
    static const uint8_t MATRIX_HEIGHT = 8;

    WINDOW* matrixWin_ = nullptr;
    std::mutex mutex_;
    uint8_t brightness_ = 50;
    Colour pixels_[8][8] = {};

    int mapColourPair(Colour c) const;
};

}  // namespace bindicator

// ABOUTME: Drives the LED display based on state machine transitions
// ABOUTME: Owns all animation logic: loading spinner, pulse, error, bin image, complete
#pragma once

#include "platform/display.h"
#include "platform/clock.h"
#include "state_change.h"
#include "colour.h"

class Renderer {
public:
    Renderer(Display& display, Clock& clock);

    void update(const StateChange& change);
    void render();

private:
    Display& display_;
    Clock& clock_;

    BindicatorState currentState_ = BindicatorState::LOADING;
    std::vector<BinType> binTypes_;

    // Animation state
    int loadingPos_ = 0;
    int animationCounter_ = 0;
    uint32_t pulseStartMs_ = 0;
    uint32_t binCycleStartMs_ = 0;
    int currentBinIndex_ = 0;

    static const int ANIMATION_SPEED = 4;
    static const uint32_t BIN_CYCLE_INTERVAL_MS = 3000;

    // Colour constants
    static const Colour ERROR_RED;
    static const Colour ERROR_DOT_BLUE;
    static const Colour ERROR_DOT_YELLOW;
    static const Colour RECYCLING_GREEN;
    static const Colour RUBBISH_BROWN;
    static const Colour SETUP_YELLOW;
    static const Colour LOADING_WHITE;
    static const Colour COMPLETE_GREEN;

    // Bitmap data
    static const uint8_t exclamation_[8][8];
    static const uint8_t binImage_[8][8];
    static const uint8_t completeImage_[8][8];

    static uint8_t getRotatedBitmapValue(const uint8_t bitmap[8][8], int row, int col);
    uint8_t calculateBrightness();
    void updateLoadingPosition();

    void renderLoading(const Colour& colour);
    void renderBitmap(const uint8_t bitmap[8][8], const Colour& stroke);
    void renderBitmapTwoColour(const uint8_t bitmap[8][8], const Colour& stroke, const Colour& dot);
    void renderIdle();
    void renderBinDue();
    void renderCompleted();
    void renderError(const Colour& dotColour);
};

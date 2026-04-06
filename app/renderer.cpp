// ABOUTME: Drives the LED display based on state machine transitions
// ABOUTME: Ports animation logic from legacy animations.cpp to use Display interface
#include "renderer.h"
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

const Colour Renderer::ERROR_RED(50, 0, 0);
const Colour Renderer::ERROR_DOT_BLUE(0, 0, 50);
const Colour Renderer::ERROR_DOT_YELLOW(50, 50, 0);
const Colour Renderer::RECYCLING_GREEN(0, 50, 0);
const Colour Renderer::RUBBISH_BROWN(40, 10, 0);
const Colour Renderer::SETUP_YELLOW(50, 50, 0);
const Colour Renderer::LOADING_WHITE(50, 50, 50);
const Colour Renderer::COMPLETE_GREEN(0, 50, 0);

const uint8_t Renderer::exclamation_[8][8] = {
    {2,0,0,0,0,0,0,2},
    {2,0,0,1,1,0,0,2},
    {2,0,0,1,1,0,0,2},
    {2,0,0,1,1,0,0,2},
    {2,0,0,1,1,0,0,2},
    {2,0,0,0,0,0,0,2},
    {2,0,0,1,1,0,0,2},
    {2,0,0,1,1,0,0,2}
};

const uint8_t Renderer::binImage_[8][8] = {
    {0,0,1,1,1,1,0,0},
    {1,1,1,1,1,1,1,1},
    {0,1,0,0,0,0,1,0},
    {0,1,0,1,1,0,1,0},
    {0,1,0,0,0,0,1,0},
    {0,1,0,1,1,0,1,0},
    {0,1,0,0,0,0,1,0},
    {0,1,1,1,1,1,1,0}
};

const uint8_t Renderer::completeImage_[8][8] = {
    {0,0,1,1,1,1,0,0},
    {0,1,0,0,0,0,1,0},
    {1,0,1,0,0,1,0,1},
    {1,0,0,0,0,0,0,1},
    {1,0,1,0,0,1,0,1},
    {1,0,0,1,1,0,0,1},
    {0,1,0,0,0,0,1,0},
    {0,0,1,1,1,1,0,0}
};

Renderer::Renderer(Display& display, Clock& clock)
    : display_(display), clock_(clock) {}

void Renderer::update(const StateChange& change) {
    currentState_ = change.newState;
    binTypes_ = change.binTypes;

    // Reset animation state on state change
    loadingPos_ = 0;
    animationCounter_ = 0;
    pulseStartMs_ = 0;
    currentBinIndex_ = 0;
    binCycleStartMs_ = clock_.millis();
}

void Renderer::render() {
    display_.clear();

    switch (currentState_) {
        case BindicatorState::LOADING:
            renderLoading(LOADING_WHITE);
            break;
        case BindicatorState::SETUP:
            renderLoading(SETUP_YELLOW);
            break;
        case BindicatorState::IDLE:
            renderIdle();
            break;
        case BindicatorState::BIN_DUE:
            renderBinDue();
            break;
        case BindicatorState::COMPLETED:
            renderCompleted();
            break;
        case BindicatorState::ERROR_WIFI:
            renderError(ERROR_DOT_YELLOW);
            break;
        case BindicatorState::ERROR_API:
            renderError(ERROR_DOT_BLUE);
            break;
    }

    display_.show();
}

uint8_t Renderer::getRotatedBitmapValue(const uint8_t bitmap[8][8], int row, int col) {
    return bitmap[7 - row][7 - col];
}

uint8_t Renderer::calculateBrightness() {
    uint32_t currentTime = clock_.millis();
    if (pulseStartMs_ == 0) {
        pulseStartMs_ = currentTime;
    }

    // 3-second sine wave pulse cycle
    float phase = ((currentTime - pulseStartMs_) % 3000) / 3000.0f;
    float sinValue = (std::sin(2.0f * static_cast<float>(M_PI) * phase) + 1.0f) / 2.0f;
    // Square for perceived brightness easing
    float easedValue = sinValue * sinValue;
    return static_cast<uint8_t>(easedValue * 255);
}

void Renderer::updateLoadingPosition() {
    animationCounter_++;
    if (animationCounter_ >= ANIMATION_SPEED) {
        animationCounter_ = 0;
        loadingPos_ = (loadingPos_ + 1) % 24;
    }
}

void Renderer::renderLoading(const Colour& colour) {
    int pos1_row, pos1_col, pos2_row, pos2_col;

    if (loadingPos_ < 6) {
        pos1_row = 1;
        pos1_col = loadingPos_ + 1;
    } else if (loadingPos_ < 12) {
        pos1_row = loadingPos_ - 4;
        pos1_col = 6;
    } else if (loadingPos_ < 18) {
        pos1_row = 6;
        pos1_col = 17 - loadingPos_;
    } else {
        pos1_row = 23 - loadingPos_;
        pos1_col = 1;
    }

    int oppositePos = (loadingPos_ + 12) % 24;

    if (oppositePos < 6) {
        pos2_row = 1;
        pos2_col = oppositePos + 1;
    } else if (oppositePos < 12) {
        pos2_row = oppositePos - 4;
        pos2_col = 6;
    } else if (oppositePos < 18) {
        pos2_row = 6;
        pos2_col = 17 - oppositePos;
    } else {
        pos2_row = 23 - oppositePos;
        pos2_col = 1;
    }

    display_.setPixel(pos1_col, pos1_row, colour);
    display_.setPixel(pos2_col, pos2_row, colour);

    updateLoadingPosition();
}

void Renderer::renderBitmap(const uint8_t bitmap[8][8], const Colour& stroke) {
    uint8_t brightness = calculateBrightness();

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            if (getRotatedBitmapValue(bitmap, row, col) == 1) {
                display_.setPixel(col, row, Colour(
                    (stroke.r * brightness) / 64,
                    (stroke.g * brightness) / 64,
                    (stroke.b * brightness) / 64
                ));
            }
        }
    }
}

void Renderer::renderBitmapTwoColour(const uint8_t bitmap[8][8],
                                      const Colour& stroke, const Colour& dot) {
    uint8_t brightness = calculateBrightness();

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            uint8_t val = getRotatedBitmapValue(bitmap, row, col);
            if (val == 1) {
                display_.setPixel(col, row, Colour(
                    (stroke.r * brightness) / 64,
                    (stroke.g * brightness) / 64,
                    (stroke.b * brightness) / 64
                ));
            } else if (val == 2) {
                display_.setPixel(col, row, Colour(
                    (dot.r * brightness) / 64,
                    (dot.g * brightness) / 64,
                    (dot.b * brightness) / 64
                ));
            }
        }
    }
}

void Renderer::renderIdle() {
    // Display stays cleared
}

void Renderer::renderBinDue() {
    if (binTypes_.empty()) return;

    // Cycle through bin types on an interval
    if (binTypes_.size() > 1) {
        uint32_t elapsed = clock_.millis() - binCycleStartMs_;
        currentBinIndex_ = (elapsed / BIN_CYCLE_INTERVAL_MS) % binTypes_.size();
    } else {
        currentBinIndex_ = 0;
    }

    renderBitmap(binImage_, binTypes_[currentBinIndex_].colour);
}

void Renderer::renderCompleted() {
    renderBitmap(completeImage_, COMPLETE_GREEN);
}

void Renderer::renderError(const Colour& dotColour) {
    renderBitmapTwoColour(exclamation_, ERROR_RED, dotColour);
}

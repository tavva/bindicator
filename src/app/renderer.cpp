// ABOUTME: Drives the LED display based on state machine transitions
// ABOUTME: Time-based animations with 30 FPS pacing and overflow-safe colour scaling
#include "src/app/renderer.h"
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace bindicator {

const Colour Renderer::ERROR_RED(255, 0, 0);
const Colour Renderer::ERROR_DOT_BLUE(0, 0, 255);
const Colour Renderer::ERROR_DOT_YELLOW(255, 255, 0);
const Colour Renderer::SETUP_YELLOW(255, 200, 0);
const Colour Renderer::LOADING_WHITE(200, 200, 200);
const Colour Renderer::COMPLETE_GREEN(0, 255, 0);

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

    uint32_t now = clock_.millis();
    loadingStartMs_ = now;
    pulseStartMs_ = 0;
    binCycleStartMs_ = now;
    currentBinIndex_ = 0;
    dirty_ = true;
}

void Renderer::render() {
    uint32_t now = clock_.millis();
    if (!dirty_ && hasRendered_ && (now - lastFrameMs_) < FRAME_INTERVAL_MS) {
        return;
    }
    lastFrameMs_ = now;
    hasRendered_ = true;
    dirty_ = false;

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

Colour Renderer::scaleColour(const Colour& c, uint8_t brightness) {
    return Colour(
        static_cast<uint8_t>((static_cast<uint16_t>(c.r) * brightness) / 255),
        static_cast<uint8_t>((static_cast<uint16_t>(c.g) * brightness) / 255),
        static_cast<uint8_t>((static_cast<uint16_t>(c.b) * brightness) / 255)
    );
}

uint8_t Renderer::calculateBrightness() {
    uint32_t currentTime = clock_.millis();
    if (pulseStartMs_ == 0) {
        pulseStartMs_ = currentTime;
    }

    // 3-second sine wave pulse cycle (starts at mid brightness so initial frame is visible)
    float phase = ((currentTime - pulseStartMs_) % PULSE_PERIOD_MS) /
                  static_cast<float>(PULSE_PERIOD_MS);
    float sinValue = (std::sin(2.0f * static_cast<float>(M_PI) * phase) + 1.0f) / 2.0f;
    // Square for perceived brightness easing
    float easedValue = sinValue * sinValue;
    return static_cast<uint8_t>(easedValue * 255.0f);
}

static void perimeterCoords(int pos, int& row, int& col) {
    if (pos < 6) {
        row = 1;
        col = pos + 1;
    } else if (pos < 12) {
        row = pos - 4;
        col = 6;
    } else if (pos < 18) {
        row = 6;
        col = 17 - pos;
    } else {
        row = 23 - pos;
        col = 1;
    }
}

void Renderer::renderLoading(const Colour& colour) {
    uint32_t elapsed = clock_.millis() - loadingStartMs_;
    int loadingPos = static_cast<int>((elapsed / LOADING_STEP_INTERVAL_MS) % 24);
    int oppositePos = (loadingPos + 12) % 24;

    int pos1_row = 0, pos1_col = 0;
    int pos2_row = 0, pos2_col = 0;
    perimeterCoords(loadingPos, pos1_row, pos1_col);
    perimeterCoords(oppositePos, pos2_row, pos2_col);

    display_.setPixel(pos1_col, pos1_row, colour);
    display_.setPixel(pos2_col, pos2_row, colour);
}

void Renderer::renderBitmap(const uint8_t bitmap[8][8], const Colour& stroke) {
    uint8_t brightness = calculateBrightness();
    Colour scaled = scaleColour(stroke, brightness);

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            if (bitmap[row][col] == 1) {
                display_.setPixel(col, row, scaled);
            }
        }
    }
}

void Renderer::renderBitmapTwoColour(const uint8_t bitmap[8][8],
                                      const Colour& stroke, const Colour& dot) {
    uint8_t brightness = calculateBrightness();
    Colour scaledStroke = scaleColour(stroke, brightness);
    Colour scaledDot = scaleColour(dot, brightness);

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            uint8_t val = bitmap[row][col];
            if (val == 1) {
                display_.setPixel(col, row, scaledStroke);
            } else if (val == 2) {
                display_.setPixel(col, row, scaledDot);
            }
        }
    }
}

void Renderer::renderIdle() {
    // Display stays cleared
}

void Renderer::renderBinDue() {
    if (binTypes_.empty()) return;

    if (binTypes_.size() > 1) {
        uint32_t elapsed = clock_.millis() - binCycleStartMs_;
        currentBinIndex_ = static_cast<int>((elapsed / BIN_CYCLE_INTERVAL_MS) % binTypes_.size());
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

}  // namespace bindicator

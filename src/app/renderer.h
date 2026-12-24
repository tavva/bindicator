// ABOUTME: Drives the LED display based on state machine transitions
// ABOUTME: Owns all animation logic: loading spinner, pulse, error, bin image, complete
#pragma once
#ifndef BINDICATOR_SRC_APP_RENDERER_H
#define BINDICATOR_SRC_APP_RENDERER_H

#include "src/platform/display.h"
#include "src/platform/clock.h"
#include "src/app/state_change.h"
#include "src/app/colour.h"

namespace bindicator {

class Renderer {
public:
    Renderer(Display& display, Clock& clock);

    void update(const StateChange& change);
    void render();
    void triggerWink();

    // Direct LED feedback during OTA firmware updates (overrides normal render until cleared)
    void renderOtaProgress(size_t written, size_t total);
    void renderOtaResult(bool success);
    void clearOtaOverride();

private:
    Display& display_;
    Clock& clock_;

    BindicatorState currentState_ = BindicatorState::LOADING;
    std::vector<BinType> binTypes_;

    // Animation state (all time-based via clock_.millis())
    uint32_t loadingStartMs_ = 0;
    uint32_t pulseStartMs_ = 0;
    uint32_t binCycleStartMs_ = 0;
    uint32_t lastFrameMs_ = 0;
    bool hasRendered_ = false;
    bool dirty_ = true;
    int currentBinIndex_ = 0;

    // OTA overlay state
    bool otaOverlayActive_ = false;
    int lastOtaLitPixels_ = -1;
    uint32_t otaUnknownStep_ = 0;

    // Idle winking smiley animation state
    bool winkActive_ = false;
    uint32_t winkStartMs_ = 0;

    static const uint32_t FRAME_INTERVAL_MS = 33;          // ~30 FPS cap
    static const uint32_t LOADING_STEP_INTERVAL_MS = 80;   // 24 steps = ~1.92s/rev
    static const uint32_t PULSE_PERIOD_MS = 3000;          // 3-second pulse
    static const uint32_t BIN_CYCLE_INTERVAL_MS = 3000;
    static const uint32_t WINK_FADE_IN_MS = 250;
    static const uint32_t WINK_OPEN_BEFORE_MS = 750;
    static const uint32_t WINK_CLOSED_END_MS = 1250;
    static const uint32_t WINK_FADE_OUT_START_MS = 1850;
    static const uint32_t WINK_TOTAL_MS = 2300;

    // Colour constants (full 0-255 RGB; hardware brightness handled by Display)
    static const Colour ERROR_RED;
    static const Colour ERROR_DOT_BLUE;
    static const Colour ERROR_DOT_YELLOW;
    static const Colour SETUP_YELLOW;
    static const Colour LOADING_WHITE;
    static const Colour COMPLETE_GREEN;
    static const Colour OTA_CYAN;
    static const Colour SMILEY_YELLOW;

    // Bitmap data (right-side-up; hardware mounting rotation lives in Esp32Display)
    static const uint8_t exclamation_[8][8];
    static const uint8_t binImage_[8][8];
    static const uint8_t completeImage_[8][8];
    static const uint8_t smileyOpenImage_[8][8];
    static const uint8_t winkImage_[8][8];

    static Colour scaleColour(const Colour& c, uint8_t brightness);
    uint8_t calculateBrightness();

    void renderLoading(const Colour& colour);
    void renderBitmap(const uint8_t bitmap[8][8], const Colour& stroke);
    void renderBitmapTwoColour(const uint8_t bitmap[8][8], const Colour& stroke, const Colour& dot);
    void renderIdle();
    void renderBinDue();
    void renderCompleted();
    void renderError(const Colour& dotColour);
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_RENDERER_H

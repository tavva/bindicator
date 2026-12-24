// ABOUTME: Tests for the Renderer animation driver
// ABOUTME: Covers all visual states, overflow-safe pulsing, time-based spinner, frame pacing
#include <gtest/gtest.h>
#include "fakes/fake_display.h"
#include "fakes/fake_clock.h"
#include "src/app/renderer.h"

using namespace bindicator;

class RendererTest : public ::testing::Test {
protected:
    FakeDisplay display;
    FakeClock clock;
    Renderer renderer{display, clock};

    bool hasAnyPixelSet() {
        for (int y = 0; y < FakeDisplay::H; y++)
            for (int x = 0; x < FakeDisplay::W; x++)
                if (display.pixels[y][x].r != 0 ||
                    display.pixels[y][x].g != 0 ||
                    display.pixels[y][x].b != 0)
                    return true;
        return false;
    }

    uint8_t maxComponent(int component) {
        uint8_t maxVal = 0;
        for (int y = 0; y < FakeDisplay::H; y++)
            for (int x = 0; x < FakeDisplay::W; x++) {
                uint8_t val = (component == 0) ? display.pixels[y][x].r :
                              (component == 1) ? display.pixels[y][x].g :
                                                 display.pixels[y][x].b;
                if (val > maxVal) maxVal = val;
            }
        return maxVal;
    }
};

TEST_F(RendererTest, LoadingStateSetsPixels) {
    StateChange change{BindicatorState::IDLE, BindicatorState::LOADING, {}};
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
}

TEST_F(RendererTest, LoadingSpinnerAdvancesWithTimeNotCallCount) {
    clock.advanceMs(100);
    StateChange change{BindicatorState::IDLE, BindicatorState::LOADING, {}};
    renderer.update(change);
    renderer.render();
    // Initial step 0 puts pixel at (col=1, row=1)
    EXPECT_GT(display.pixels[1][1].r, 0u);

    // Advance 80ms -> step 1 puts pixel at (col=2, row=1)
    clock.advanceMs(80);
    renderer.render();
    EXPECT_EQ(display.pixels[1][1].r, 0u);
    EXPECT_GT(display.pixels[1][2].r, 0u);
}

TEST_F(RendererTest, FramePacingThrottlesRapidRenderCalls) {
    clock.advanceMs(100);
    StateChange change{BindicatorState::IDLE, BindicatorState::LOADING, {}};
    renderer.update(change);
    renderer.render();
    int showsAfterFirst = display.showCount;

    // Immediate second render (0ms elapsed) is throttled
    renderer.render();
    EXPECT_EQ(display.showCount, showsAfterFirst);

    // After 40ms, next frame renders
    clock.advanceMs(40);
    renderer.render();
    EXPECT_EQ(display.showCount, showsAfterFirst + 1);
}

TEST_F(RendererTest, IdleStateClearsDisplay) {
    StateChange loading{BindicatorState::IDLE, BindicatorState::LOADING, {}};
    renderer.update(loading);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());

    StateChange idle{BindicatorState::LOADING, BindicatorState::IDLE, {}};
    renderer.update(idle);
    renderer.render();
    EXPECT_FALSE(hasAnyPixelSet());
}

TEST_F(RendererTest, BinDuePulsesFull255ColourWithoutOverflow) {
    // Full 255 green (default ConfigService colour) must rise smoothly to peak 255 without wrapping
    BinType recycling{"recycling", "(recycling)", Colour(0, 255, 0)};
    StateChange change{BindicatorState::LOADING, BindicatorState::BIN_DUE, {recycling}};
    clock.advanceMs(1000);
    renderer.update(change);

    uint8_t prev = 0;
    // Quarter period (0ms -> 750ms): sine rises monotonically from mid (~63) to peak (255)
    for (int t = 0; t <= 750; t += 50) {
        if (t > 0) clock.advanceMs(50);
        renderer.render();
        uint8_t g = maxComponent(1);
        EXPECT_GE(g, prev) << "Brightness wrapped/dropped at t=" << t;
        prev = g;
    }
    EXPECT_GE(prev, 250u);
    EXPECT_EQ(maxComponent(0), 0u);
    EXPECT_EQ(maxComponent(2), 0u);
}

TEST_F(RendererTest, CompletedStateSetsPixels) {
    StateChange change{BindicatorState::BIN_DUE, BindicatorState::COMPLETED, {}};
    clock.advanceMs(750);
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
    EXPECT_GT(maxComponent(1), 0u);
}

TEST_F(RendererTest, ErrorWifiSetsPixels) {
    StateChange change{BindicatorState::LOADING, BindicatorState::ERROR_WIFI, {}};
    clock.advanceMs(750);
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
}

TEST_F(RendererTest, ErrorApiSetsPixels) {
    StateChange change{BindicatorState::LOADING, BindicatorState::ERROR_API, {}};
    clock.advanceMs(750);
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
}

TEST_F(RendererTest, SetupStateSetsPixels) {
    StateChange change{BindicatorState::LOADING, BindicatorState::SETUP, {}};
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
}

TEST_F(RendererTest, MultipleBinTypesCycleBetweenColours) {
    BinType recycling{"recycling", "(recycling)", Colour(0, 255, 0)};
    BinType rubbish{"rubbish", "(rubbish)", Colour(255, 0, 0)};
    StateChange change{BindicatorState::LOADING, BindicatorState::BIN_DUE,
                       {recycling, rubbish}};
    clock.advanceMs(750);
    renderer.update(change);

    renderer.render();
    EXPECT_GT(maxComponent(1), 0u);
    EXPECT_EQ(maxComponent(0), 0u);

    // Advance past 3000ms cycle interval -> switches to rubbish (red)
    clock.advanceMs(3100);
    renderer.render();
    EXPECT_GT(maxComponent(0), 0u);
    EXPECT_EQ(maxComponent(1), 0u);
}

TEST_F(RendererTest, RenderWithoutUpdateDoesNotCrash) {
    renderer.render();
    EXPECT_GT(display.showCount, 0);
}

TEST_F(RendererTest, OtaProgressFillsPixelsProportionallyAndThrottlesRedraws) {
    int showsBefore = display.showCount;
    renderer.renderOtaProgress(50, 100);  // 50% -> 32 pixels
    EXPECT_EQ(display.showCount, showsBefore + 1);

    int lit = 0;
    for (int y = 0; y < FakeDisplay::H; y++)
        for (int x = 0; x < FakeDisplay::W; x++)
            if (display.pixels[y][x].b > 0) lit++;
    EXPECT_EQ(lit, 32);

    // Same pixel bucket does not trigger redundant show()
    renderer.renderOtaProgress(51, 100);
    EXPECT_EQ(display.showCount, showsBefore + 1);

    // Normal render() is suppressed while OTA overlay is active
    clock.advanceMs(100);
    renderer.render();
    EXPECT_EQ(display.showCount, showsBefore + 1);

    // 100% fills all 64 pixels
    renderer.renderOtaProgress(100, 100);
    lit = 0;
    for (int y = 0; y < FakeDisplay::H; y++)
        for (int x = 0; x < FakeDisplay::W; x++)
            if (display.pixels[y][x].b > 0) lit++;
    EXPECT_EQ(lit, 64);

    // Clearing override resumes normal rendering
    renderer.clearOtaOverride();
    StateChange idle{BindicatorState::LOADING, BindicatorState::IDLE, {}};
    renderer.update(idle);
    renderer.render();
    EXPECT_FALSE(hasAnyPixelSet());
}

TEST_F(RendererTest, OtaResultDrawsGreenOnSuccessAndRedOnFailure) {
    renderer.renderOtaResult(true);
    EXPECT_GT(maxComponent(1), 0u);
    EXPECT_EQ(maxComponent(0), 0u);

    renderer.renderOtaResult(false);
    EXPECT_GT(maxComponent(0), 0u);
    EXPECT_EQ(maxComponent(1), 0u);
}

TEST_F(RendererTest, IdleWinkShowsSmileyWinksThenReturnsBlank) {
    StateChange idle{BindicatorState::LOADING, BindicatorState::IDLE, {}};
    clock.advanceMs(100);
    renderer.update(idle);
    renderer.render();
    EXPECT_FALSE(hasAnyPixelSet());

    // Trigger wink: both 2x2 eyes open initially (top rows at row=1, cols 1-2 and 5-6)
    renderer.triggerWink();
    renderer.render();
    EXPECT_GT(display.pixels[1][1].r, 0u);
    EXPECT_GT(display.pixels[1][5].r, 0u);
    EXPECT_GT(display.pixels[2][5].r, 0u);

    // Mid-animation (~950ms): right eye closes to horizontal bar (row=1 off, row=2 on)
    clock.advanceMs(950);
    renderer.render();
    EXPECT_GT(display.pixels[1][1].r, 0u);
    EXPECT_EQ(display.pixels[1][5].r, 0u);
    EXPECT_GT(display.pixels[2][5].r, 0u);

    // After wink (~1450ms): both 2x2 eyes open again
    clock.advanceMs(500);
    renderer.render();
    EXPECT_GT(display.pixels[1][1].r, 0u);
    EXPECT_GT(display.pixels[1][5].r, 0u);

    // Past total duration (~2400ms): screen returns blank
    clock.advanceMs(950);
    renderer.render();
    EXPECT_FALSE(hasAnyPixelSet());
}

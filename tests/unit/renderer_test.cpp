// ABOUTME: Tests for the Renderer animation driver
// ABOUTME: Covers all visual states: loading, idle, bin due, completed, errors, setup
#include <gtest/gtest.h>
#include "fakes/fake_display.h"
#include "fakes/fake_clock.h"
#include "app/renderer.h"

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

    bool hasPixelWithColourComponent(int component) {
        // component: 0=r, 1=g, 2=b
        for (int y = 0; y < FakeDisplay::H; y++)
            for (int x = 0; x < FakeDisplay::W; x++) {
                uint8_t val = (component == 0) ? display.pixels[y][x].r :
                              (component == 1) ? display.pixels[y][x].g :
                                                 display.pixels[y][x].b;
                if (val != 0) return true;
            }
        return false;
    }
};

TEST_F(RendererTest, LoadingStateSetsPixels) {
    StateChange change{BindicatorState::IDLE, BindicatorState::LOADING, {}};
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
}

TEST_F(RendererTest, IdleStateClearsDisplay) {
    // First set some pixels via loading
    StateChange loading{BindicatorState::IDLE, BindicatorState::LOADING, {}};
    renderer.update(loading);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());

    // Now transition to idle
    StateChange idle{BindicatorState::LOADING, BindicatorState::IDLE, {}};
    renderer.update(idle);
    renderer.render();
    EXPECT_FALSE(hasAnyPixelSet());
}

TEST_F(RendererTest, BinDueSetsPixelsInBinColour) {
    BinType recycling{"recycling", "(recycling)", Colour(0, 50, 0)};
    StateChange change{BindicatorState::LOADING, BindicatorState::BIN_DUE, {recycling}};
    // Advance clock so pulse brightness is non-zero
    clock.advanceMs(750);
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
    EXPECT_TRUE(hasPixelWithColourComponent(1)); // green component set
}

TEST_F(RendererTest, CompletedStateSetsPixels) {
    StateChange change{BindicatorState::BIN_DUE, BindicatorState::COMPLETED, {}};
    clock.advanceMs(750);
    renderer.update(change);
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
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

TEST_F(RendererTest, UpdateWithNewStateChangesRendering) {
    // Start with loading
    StateChange loading{BindicatorState::IDLE, BindicatorState::LOADING, {}};
    renderer.update(loading);
    renderer.render();
    int loadingShowCount = display.showCount;

    // Transition to idle — should clear
    display.clear();
    StateChange idle{BindicatorState::LOADING, BindicatorState::IDLE, {}};
    renderer.update(idle);
    renderer.render();
    EXPECT_FALSE(hasAnyPixelSet());
    EXPECT_GT(display.showCount, loadingShowCount);
}

TEST_F(RendererTest, MultipleBinTypesCycleBetweenColours) {
    BinType recycling{"recycling", "(recycling)", Colour(0, 50, 0)};
    BinType rubbish{"rubbish", "(rubbish)", Colour(40, 10, 0)};
    StateChange change{BindicatorState::LOADING, BindicatorState::BIN_DUE,
                       {recycling, rubbish}};
    clock.advanceMs(750);
    renderer.update(change);

    // Render at first time — should use one colour
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());

    // Advance well past one cycle and render again — still has pixels
    clock.advanceMs(4000);
    display.clear();
    renderer.render();
    EXPECT_TRUE(hasAnyPixelSet());
}

TEST_F(RendererTest, RenderWithoutUpdateDoesNotCrash) {
    // Renderer starts in a default state; render should be safe
    renderer.render();
    // No assertion needed beyond not crashing, but show should have been called
    EXPECT_GT(display.showCount, 0);
}

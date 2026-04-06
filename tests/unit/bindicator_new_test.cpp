// ABOUTME: Tests for the Bindicator state machine (rewrite)
// ABOUTME: Covers state transitions, persistence, reset logic, and StateProvider interface
#include <gtest/gtest.h>
#include "fakes/fake_clock.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_log.h"
#include "services/config_service.h"
#include "app/state_provider.h"
#include "app/bindicator.h"

class BindicatorNewTest : public ::testing::Test {
protected:
    FakeClock clock;
    FakeStorage storage;
    FakeLog log;
    ConfigService config{storage, log};
    Bindicator bindicator{clock, config, storage};
};

TEST_F(BindicatorNewTest, StartsInLoadingState) {
    EXPECT_EQ(bindicator.getState(), BindicatorState::LOADING);
}

TEST_F(BindicatorNewTest, TransitionToIdleFromLoading) {
    bindicator.transitionTo(BindicatorState::IDLE);
    EXPECT_EQ(bindicator.getState(), BindicatorState::IDLE);
}

TEST_F(BindicatorNewTest, TransitionToBinDueStoresBinTypes) {
    std::vector<BinType> bins = {
        {"recycling", "(recycling)", Colour(0, 255, 0)},
    };
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);
    EXPECT_EQ(bindicator.getState(), BindicatorState::BIN_DUE);
    ASSERT_EQ(bindicator.getDueBins().size(), 1u);
    EXPECT_EQ(bindicator.getDueBins()[0].name, "recycling");
}

TEST_F(BindicatorNewTest, MarkBinsDoneTransitionsToCompleted) {
    std::vector<BinType> bins = {
        {"rubbish", "(rubbish)", Colour(255, 0, 0)},
    };
    clock.utcTime = 1000;
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);

    clock.utcTime = 2000;
    bindicator.markBinsDone();
    EXPECT_EQ(bindicator.getState(), BindicatorState::COMPLETED);
}

TEST_F(BindicatorNewTest, UndoBinsDoneRestoresBinDue) {
    std::vector<BinType> bins = {
        {"recycling", "(recycling)", Colour(0, 255, 0)},
        {"rubbish", "(rubbish)", Colour(255, 0, 0)},
    };
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);
    bindicator.markBinsDone();
    EXPECT_EQ(bindicator.getState(), BindicatorState::COMPLETED);

    bindicator.undoBinsDone();
    EXPECT_EQ(bindicator.getState(), BindicatorState::BIN_DUE);
    ASSERT_EQ(bindicator.getDueBins().size(), 2u);
    EXPECT_EQ(bindicator.getDueBins()[0].name, "recycling");
    EXPECT_EQ(bindicator.getDueBins()[1].name, "rubbish");
}

TEST_F(BindicatorNewTest, MarkBinsDoneInIdleDoesNothing) {
    bindicator.transitionTo(BindicatorState::IDLE);
    bindicator.markBinsDone();
    EXPECT_EQ(bindicator.getState(), BindicatorState::IDLE);
}

TEST_F(BindicatorNewTest, ErrorStateTransitions) {
    bindicator.transitionTo(BindicatorState::ERROR_WIFI);
    EXPECT_EQ(bindicator.getState(), BindicatorState::ERROR_WIFI);

    bindicator.transitionTo(BindicatorState::LOADING);
    EXPECT_EQ(bindicator.getState(), BindicatorState::LOADING);
}

TEST_F(BindicatorNewTest, ShouldResetAfterConfiguredHour) {
    std::vector<BinType> bins = {
        {"recycling", "(recycling)", Colour(0, 255, 0)},
    };
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);
    bindicator.markBinsDone();
    EXPECT_EQ(bindicator.getState(), BindicatorState::COMPLETED);

    config.setResetHour(3);
    clock.setLocalHour(3);
    EXPECT_TRUE(bindicator.shouldReset());
}

TEST_F(BindicatorNewTest, ShouldResetFalseBeforeResetHour) {
    std::vector<BinType> bins = {
        {"recycling", "(recycling)", Colour(0, 255, 0)},
    };
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);
    bindicator.markBinsDone();

    config.setResetHour(3);
    clock.setLocalHour(2);
    EXPECT_FALSE(bindicator.shouldReset());
}

TEST_F(BindicatorNewTest, ShouldResetFalseWhenNotCompleted) {
    bindicator.transitionTo(BindicatorState::IDLE);
    config.setResetHour(3);
    clock.setLocalHour(4);
    EXPECT_FALSE(bindicator.shouldReset());
}

TEST_F(BindicatorNewTest, StatePersistsAndRestores) {
    std::vector<BinType> bins = {
        {"recycling", "(recycling)", Colour(0, 255, 0)},
        {"rubbish", "(rubbish)", Colour(255, 0, 0)},
    };
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);

    // Create a second Bindicator from the same storage
    Bindicator restored{clock, config, storage};
    restored.restore();
    EXPECT_EQ(restored.getState(), BindicatorState::BIN_DUE);
    ASSERT_EQ(restored.getDueBins().size(), 2u);
    EXPECT_EQ(restored.getDueBins()[0].name, "recycling");
    EXPECT_EQ(restored.getDueBins()[1].name, "rubbish");
}

TEST_F(BindicatorNewTest, GetDueBinsReturnsBinsFromTransition) {
    EXPECT_TRUE(bindicator.getDueBins().empty());

    std::vector<BinType> bins = {
        {"garden", "(garden)", Colour(0, 128, 0)},
    };
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);
    ASSERT_EQ(bindicator.getDueBins().size(), 1u);
    EXPECT_EQ(bindicator.getDueBins()[0].name, "garden");
}

TEST_F(BindicatorNewTest, ImplementsStateProviderInterface) {
    StateProvider* provider = &bindicator;
    EXPECT_EQ(provider->getState(), BindicatorState::LOADING);
    EXPECT_TRUE(provider->getDueBins().empty());
}

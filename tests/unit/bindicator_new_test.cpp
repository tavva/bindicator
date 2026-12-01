// ABOUTME: Tests for the Bindicator state machine
// ABOUTME: Covers state transitions, persistence, same-day & next-day reset logic
#include <gtest/gtest.h>
#include "fakes/fake_clock.h"
#include "fakes/fake_storage.h"
#include "fakes/fake_log.h"
#include "src/services/config_service.h"
#include "src/app/state_provider.h"
#include "src/app/bindicator.h"

using namespace bindicator;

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
    clock.setLocalDate(2026, 4, 5, 19, 0);
    clock.utcTime = 1775415600;
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);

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

TEST_F(BindicatorNewTest, MarkedDoneAfterResetHourWaitsUntilNextDayResetHour) {
    config.setResetHour(3);
    clock.setLocalDate(2026, 4, 5, 19, 0);  // 7:00 PM
    bindicator.transitionTo(BindicatorState::BIN_DUE, {{"recycling", "(recycling)", Colour(0, 255, 0)}});
    bindicator.markBinsDone();

    // Same evening (19:01 and 23:59) — MUST NOT reset!
    clock.setLocalDate(2026, 4, 5, 19, 1);
    EXPECT_FALSE(bindicator.shouldReset());

    clock.setLocalDate(2026, 4, 5, 23, 59);
    EXPECT_FALSE(bindicator.shouldReset());

    // Next morning before reset hour (02:59) — still MUST NOT reset
    clock.setLocalDate(2026, 4, 6, 2, 59);
    EXPECT_FALSE(bindicator.shouldReset());

    // Next morning at reset hour (03:00) — NOW reset!
    clock.setLocalDate(2026, 4, 6, 3, 0);
    EXPECT_TRUE(bindicator.shouldReset());
}

TEST_F(BindicatorNewTest, MarkedDoneBeforeResetHourResetsSameMorning) {
    config.setResetHour(3);
    clock.setLocalDate(2026, 4, 6, 1, 0);  // 1:00 AM
    bindicator.transitionTo(BindicatorState::BIN_DUE, {{"recycling", "(recycling)", Colour(0, 255, 0)}});
    bindicator.markBinsDone();

    clock.setLocalDate(2026, 4, 6, 2, 59);
    EXPECT_FALSE(bindicator.shouldReset());

    clock.setLocalDate(2026, 4, 6, 3, 0);
    EXPECT_TRUE(bindicator.shouldReset());
}

TEST_F(BindicatorNewTest, MultiDayOfflineAlwaysResets) {
    config.setResetHour(3);
    clock.setLocalDate(2026, 4, 5, 19, 0);
    bindicator.transitionTo(BindicatorState::BIN_DUE, {{"recycling", "(recycling)", Colour(0, 255, 0)}});
    bindicator.markBinsDone();

    // Two days later at 1am (before 3am, but a full reset boundary already passed!)
    clock.setLocalDate(2026, 4, 7, 1, 0);
    EXPECT_TRUE(bindicator.shouldReset());
}

TEST_F(BindicatorNewTest, ShouldResetFalseWhenNotCompleted) {
    bindicator.transitionTo(BindicatorState::IDLE);
    config.setResetHour(3);
    clock.setLocalDate(2026, 4, 6, 4, 0);
    EXPECT_FALSE(bindicator.shouldReset());
}

TEST_F(BindicatorNewTest, CompletedStateAndTimestampPersistAcrossReboot) {
    config.setResetHour(3);
    clock.setLocalDate(2026, 4, 5, 19, 0);
    bindicator.transitionTo(BindicatorState::BIN_DUE, {{"recycling", "(recycling)", Colour(0, 255, 0)}});
    bindicator.markBinsDone();

    // Reboot same evening
    Bindicator restored{clock, config, storage};
    restored.restore();
    EXPECT_EQ(restored.getState(), BindicatorState::COMPLETED);
    EXPECT_FALSE(restored.shouldReset());

    // Advance to next morning 3am
    clock.setLocalDate(2026, 4, 6, 3, 0);
    EXPECT_TRUE(restored.shouldReset());
}

TEST_F(BindicatorNewTest, StatePersistsAndRestores) {
    std::vector<BinType> bins = {
        {"recycling", "(recycling)", Colour(0, 255, 0)},
        {"rubbish", "(rubbish)", Colour(255, 0, 0)},
    };
    bindicator.transitionTo(BindicatorState::BIN_DUE, bins);

    Bindicator restored{clock, config, storage};
    restored.restore();
    EXPECT_EQ(restored.getState(), BindicatorState::BIN_DUE);
    ASSERT_EQ(restored.getDueBins().size(), 2u);
    EXPECT_EQ(restored.getDueBins()[0].name, "recycling");
    EXPECT_EQ(restored.getDueBins()[1].name, "rubbish");
}

TEST_F(BindicatorNewTest, ImplementsStateProviderInterface) {
    StateProvider* provider = &bindicator;
    EXPECT_EQ(provider->getState(), BindicatorState::LOADING);
    EXPECT_TRUE(provider->getDueBins().empty());
}

// ABOUTME: Compilation test for shared types and platform interfaces
// ABOUTME: Ensures all headers compile cleanly with no missing includes
#include <gtest/gtest.h>

#include "app/colour.h"
#include "app/bin_type.h"
#include "app/state.h"
#include "app/state_change.h"
#include "app/calendar_result.h"
#include "app/retry_policy.h"
#include "platform/display.h"
#include "platform/network.h"
#include "platform/http_server.h"
#include "platform/storage.h"
#include "platform/input.h"
#include "platform/clock.h"
#include "platform/task_runner.h"
#include "platform/log.h"

TEST(TypesCompile, AllHeadersCompile) {
    SUCCEED();
}

#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_display.h"
#include "fakes/fake_input.h"
#include "fakes/fake_network.h"
#include "fakes/fake_http_server.h"
#include "fakes/fake_task_runner.h"
#include "fakes/fake_log.h"

TEST(FakesCompile, AllFakesCompile) {
    FakeStorage storage;
    FakeClock clock;
    FakeDisplay display;
    FakeInput input;
    FakeNetwork network;
    FakeHttpServer httpServer;
    FakeTaskRunner taskRunner;
    FakeLog log;
    SUCCEED();
}

TEST(RetryPolicy, DelayCalculation) {
    RetryPolicy policy{1000, 10000, 2.0};
    EXPECT_EQ(policy.delayForAttempt(0), 1000u);
    EXPECT_EQ(policy.delayForAttempt(1), 2000u);
    EXPECT_EQ(policy.delayForAttempt(2), 4000u);
    EXPECT_EQ(policy.delayForAttempt(3), 8000u);
    EXPECT_EQ(policy.delayForAttempt(4), 10000u);  // capped at max
}

TEST(StateConversion, RoundTrips) {
    EXPECT_EQ(stringToState(stateToString(BindicatorState::IDLE)), BindicatorState::IDLE);
    EXPECT_EQ(stringToState(stateToString(BindicatorState::BIN_DUE)), BindicatorState::BIN_DUE);
    EXPECT_EQ(stringToState(stateToString(BindicatorState::ERROR_WIFI)), BindicatorState::ERROR_WIFI);
}

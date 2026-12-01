// ABOUTME: Compilation test for shared types and platform interfaces
// ABOUTME: Ensures all headers compile cleanly with no missing includes
#include <gtest/gtest.h>

#include "src/app/colour.h"
#include "src/app/bin_type.h"
#include "src/app/state.h"
#include "src/app/state_change.h"
#include "src/app/calendar_result.h"
#include "src/app/retry_policy.h"
#include "src/platform/display.h"
#include "src/platform/network.h"
#include "src/platform/http_server.h"
#include "src/platform/storage.h"
#include "src/platform/input.h"
#include "src/platform/clock.h"
#include "src/platform/task_runner.h"
#include "src/platform/log.h"

#include "fakes/fake_storage.h"
#include "fakes/fake_clock.h"
#include "fakes/fake_display.h"
#include "fakes/fake_input.h"
#include "fakes/fake_network.h"
#include "fakes/fake_http_server.h"
#include "fakes/fake_task_runner.h"
#include "fakes/fake_log.h"

using namespace bindicator;

TEST(TypesCompile, AllHeadersCompile) {
    SUCCEED();
}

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
    RetryPolicy policy{1000, 10000, 2.0f};
    EXPECT_EQ(policy.delayForAttempt(0), 1000u);
    EXPECT_EQ(policy.delayForAttempt(1), 2000u);
    EXPECT_EQ(policy.delayForAttempt(2), 4000u);
    EXPECT_EQ(policy.delayForAttempt(3), 8000u);
    EXPECT_EQ(policy.delayForAttempt(4), 10000u);
    EXPECT_EQ(policy.delayForAttempt(50), 10000u);  // does not overflow float
}

TEST(StateConversion, RoundTrips) {
    EXPECT_EQ(stringToState(stateToString(BindicatorState::IDLE)), BindicatorState::IDLE);
    EXPECT_EQ(stringToState(stateToString(BindicatorState::BIN_DUE)), BindicatorState::BIN_DUE);
    EXPECT_EQ(stringToState(stateToString(BindicatorState::ERROR_WIFI)), BindicatorState::ERROR_WIFI);
}

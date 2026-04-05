// ABOUTME: Notification sent when the state machine transitions
// ABOUTME: Consumed by the Renderer via a mailbox
#pragma once

#include "state.h"
#include "bin_type.h"
#include <vector>

struct StateChange {
    BindicatorState oldState;
    BindicatorState newState;
    std::vector<BinType> binTypes;  // populated when entering BIN_DUE
};

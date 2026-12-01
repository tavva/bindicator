// ABOUTME: Notification sent when the state machine transitions
// ABOUTME: Consumed by the Renderer to update animations
#pragma once
#ifndef BINDICATOR_SRC_APP_STATE_CHANGE_H
#define BINDICATOR_SRC_APP_STATE_CHANGE_H

#include "src/app/state.h"
#include "src/app/bin_type.h"
#include <vector>

namespace bindicator {

struct StateChange {
    BindicatorState oldState;
    BindicatorState newState;
    std::vector<BinType> binTypes;  // populated when entering BIN_DUE
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_STATE_CHANGE_H

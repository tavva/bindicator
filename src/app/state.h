// ABOUTME: Bindicator state machine states
// ABOUTME: Defines all possible device states and string conversion
#pragma once
#ifndef BINDICATOR_SRC_APP_STATE_H
#define BINDICATOR_SRC_APP_STATE_H

#include <cstring>

namespace bindicator {

enum class BindicatorState {
    LOADING,
    SETUP,
    IDLE,
    BIN_DUE,
    COMPLETED,
    ERROR_WIFI,
    ERROR_API
};

inline const char* stateToString(BindicatorState state) {
    switch (state) {
        case BindicatorState::LOADING:    return "LOADING";
        case BindicatorState::SETUP:      return "SETUP";
        case BindicatorState::IDLE:       return "IDLE";
        case BindicatorState::BIN_DUE:    return "BIN_DUE";
        case BindicatorState::COMPLETED:  return "COMPLETED";
        case BindicatorState::ERROR_WIFI: return "ERROR_WIFI";
        case BindicatorState::ERROR_API:  return "ERROR_API";
    }
    return "UNKNOWN";
}

inline BindicatorState stringToState(const char* str) {
    if (strcmp(str, "LOADING") == 0)    return BindicatorState::LOADING;
    if (strcmp(str, "SETUP") == 0)      return BindicatorState::SETUP;
    if (strcmp(str, "IDLE") == 0)       return BindicatorState::IDLE;
    if (strcmp(str, "BIN_DUE") == 0)    return BindicatorState::BIN_DUE;
    if (strcmp(str, "COMPLETED") == 0)  return BindicatorState::COMPLETED;
    if (strcmp(str, "ERROR_WIFI") == 0) return BindicatorState::ERROR_WIFI;
    if (strcmp(str, "ERROR_API") == 0)  return BindicatorState::ERROR_API;
    return BindicatorState::LOADING;
}

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_STATE_H

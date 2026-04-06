// ABOUTME: Read-only interface for querying current device state
// ABOUTME: Implemented by Bindicator, consumed by WebServer
#pragma once

#include "state.h"
#include "bin_type.h"
#include <vector>

class StateProvider {
public:
    virtual BindicatorState getState() const = 0;
    virtual std::vector<BinType> getDueBins() const = 0;
    virtual ~StateProvider() = default;
};

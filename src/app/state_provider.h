// ABOUTME: Read-only interface for querying current device state
// ABOUTME: Implemented by Bindicator, consumed by WebServer
#pragma once
#ifndef BINDICATOR_SRC_APP_STATE_PROVIDER_H
#define BINDICATOR_SRC_APP_STATE_PROVIDER_H

#include "src/app/state.h"
#include "src/app/bin_type.h"
#include <vector>

namespace bindicator {

class StateProvider {
public:
    virtual BindicatorState getState() const = 0;
    virtual std::vector<BinType> getDueBins() const = 0;
    virtual ~StateProvider() = default;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_STATE_PROVIDER_H

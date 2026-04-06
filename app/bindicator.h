// ABOUTME: Core state machine for the Bindicator device
// ABOUTME: Pure logic — no display, no network, no tasks
#pragma once

#include "state_provider.h"
#include "state.h"
#include "bin_type.h"
#include "platform/clock.h"
#include "services/config_service.h"
#include "platform/storage.h"
#include <vector>

class Bindicator : public StateProvider {
public:
    Bindicator(Clock& clock, ConfigService& config, Storage& storage);

    void transitionTo(BindicatorState state,
                      const std::vector<BinType>& binTypes = {});
    void markBinsDone();
    void undoBinsDone();
    bool shouldReset() const;
    void restore();

    BindicatorState getState() const override;
    std::vector<BinType> getDueBins() const override;

private:
    void persist();

    Clock& clock_;
    ConfigService& config_;
    Storage& storage_;

    BindicatorState state_ = BindicatorState::LOADING;
    std::vector<BinType> dueBins_;
};
